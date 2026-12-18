#include "vp3reader.h"

#include <QFile>
#include <QPointF>
#include <QtEndian>

#include <utility>

namespace
{
constexpr qsizetype MaximumFileSize = 50 * 1024 * 1024;
constexpr int MaximumStitches = 1000000;
constexpr qreal PixelsPerMillimeter = 96.0 / 25.4;

qint32 readSigned32(const QByteArray &data, qsizetype offset)
{
    return static_cast<qint32>(qFromBigEndian<quint32>(
        reinterpret_cast<const uchar *>(data.constData() + offset)));
}

qint16 readSigned16(const QByteArray &data, qsizetype offset)
{
    return static_cast<qint16>(qFromBigEndian<quint16>(
        reinterpret_cast<const uchar *>(data.constData() + offset)));
}

quint16 readUnsigned16(const QByteArray &data, qsizetype offset)
{
    return qFromBigEndian<quint16>(
        reinterpret_cast<const uchar *>(data.constData() + offset));
}

quint32 readUnsigned32(const QByteArray &data, qsizetype offset)
{
    return qFromBigEndian<quint32>(
        reinterpret_cast<const uchar *>(data.constData() + offset));
}

bool skipString16(const QByteArray &data, qsizetype *cursor)
{
    if (*cursor < 0 || *cursor + 2 > data.size())
        return false;
    const quint16 length = readUnsigned16(data, *cursor);
    *cursor += 2;
    if (*cursor + length > data.size())
        return false;
    *cursor += length;
    return true;
}

bool skipString8(const QByteArray &data, qsizetype *cursor)
{
    return skipString16(data, cursor);
}

qreal toCanvasX(qint64 x)
{
    return x * PixelsPerMillimeter;
}

qreal toCanvasY(qint64 y)
{
    return -y * PixelsPerMillimeter;
}
}

bool Vp3Reader::read(const QString &path, DstDocument *document,
                     QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };
    if (!document)
        return fail("No destination was provided for the VP3 data.");

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(file.errorString());
    const QByteArray bytes = file.readAll();
    if (bytes.size() < 16 || bytes.size() > MaximumFileSize ||
        bytes.left(6) != QByteArray("%vsm%\0", 6))
    {
        return fail("This is not a supported Husqvarna/Viking VP3 file.");
    }

    qsizetype cursor = 6;
    if (!skipString16(bytes, &cursor) || cursor + 7 > bytes.size())
        return fail("The VP3 file header is truncated.");
    cursor += 7;
    if (!skipString16(bytes, &cursor) || cursor + 32 + 8 + 27 > bytes.size())
        return fail("The VP3 design header is truncated.");
    cursor += 32;
    const qint64 centerX = readSigned32(bytes, cursor) / 100;
    const qint64 centerY = -qint64(readSigned32(bytes, cursor + 4)) / 100;
    cursor += 8 + 27;
    if (!skipString16(bytes, &cursor) || cursor + 24 > bytes.size())
        return fail("The VP3 design settings are truncated.");
    cursor += 24;
    if (!skipString16(bytes, &cursor) || cursor + 2 > bytes.size())
        return fail("The VP3 color table header is truncated.");
    const quint16 colorBlocks = readUnsigned16(bytes, cursor);
    cursor += 2;
    if (colorBlocks == 0 || colorBlocks > 255)
        return fail("The VP3 file has an invalid color-block count.");

    DstDocument parsed;
    for (quint16 layer = 0; layer < colorBlocks; ++layer)
    {
        parsed.colorChanges = layer;
        if (cursor + 7 > bytes.size() ||
            bytes.mid(cursor, 3) != QByteArray::fromHex("000500"))
        {
            return fail("The VP3 color block is missing or malformed.");
        }
        cursor += 3;
        const quint32 blockLength = readUnsigned32(bytes, cursor);
        cursor += 4;
        const quint64 blockEnd64 = quint64(cursor) + blockLength;
        if (blockLength < 24 || blockEnd64 > quint64(bytes.size()))
            return fail("The VP3 color block extends beyond the file.");
        const qsizetype blockEnd = static_cast<qsizetype>(blockEnd64);
        qint64 positionX = centerX + qint64(readSigned32(bytes, cursor)) / 100;
        qint64 positionY = centerY - qint64(readSigned32(bytes, cursor + 4)) / 100;
        cursor += 8;

        if (cursor + 2 > blockEnd)
            return fail("The VP3 thread information is truncated.");
        const unsigned char colorEntries =
            static_cast<unsigned char>(bytes.at(cursor++));
        ++cursor; // color transition
        if (colorEntries == 0 || cursor + qsizetype(colorEntries) * 6 + 2 > blockEnd)
            return fail("The VP3 thread palette is malformed.");
        cursor += qsizetype(colorEntries) * 6;
        cursor += 2; // thread type and weight
        if (!skipString8(bytes, &cursor) || !skipString8(bytes, &cursor) ||
            !skipString8(bytes, &cursor) || cursor + 18 > blockEnd)
        {
            return fail("The VP3 thread description is truncated.");
        }
        cursor += 15;
        if (bytes.mid(cursor, 3) != QByteArray::fromHex("0af600"))
            return fail("The VP3 stitch block marker is invalid.");
        cursor += 3;

        if (blockEnd <= cursor || bytes.at(blockEnd - 1) != '\0')
            return fail("The VP3 stitch block trailer is invalid.");
        const qsizetype stitchEnd = blockEnd - 1;
        auto addStitch = [&](qint64 dx, qint64 dy)
        {
            const QPointF start(toCanvasX(positionX), toCanvasY(positionY));
            positionX += dx;
            positionY += dy;
            const QPointF end(toCanvasX(positionX), toCanvasY(positionY));
            parsed.stitches.append(QLineF(start, end));
            parsed.stitchColors.append(layer);
            ++parsed.stitchCount;
        };

        while (cursor + 2 <= stitchEnd)
        {
            const unsigned char x = static_cast<unsigned char>(bytes.at(cursor++));
            const unsigned char y = static_cast<unsigned char>(bytes.at(cursor++));
            if (x != 0x80)
            {
                if (parsed.stitches.size() >= MaximumStitches)
                    return fail("This VP3 file exceeds the preview limit of one million stitches.");
                addStitch(x < 0x80 ? x : int(x) - 256,
                          y < 0x80 ? y : int(y) - 256);
                continue;
            }
            if (y == 0x01)
            {
                if (cursor + 6 > stitchEnd)
                    return fail("The VP3 long stitch record is truncated.");
                const qint16 dx = readSigned16(bytes, cursor);
                const qint16 dy = readSigned16(bytes, cursor + 2);
                cursor += 6; // two deltas followed by the 80 02 terminator
                if (parsed.stitches.size() >= MaximumStitches)
                    return fail("This VP3 file exceeds the preview limit of one million stitches.");
                addStitch(dx, dy);
            }
            // 80 03 is a trim marker and 80 02 terminates a long record.
            // VP3 has no jump command.
        }
        if (cursor != stitchEnd)
            return fail("The VP3 stitch block ends with an incomplete record.");
        cursor = blockEnd;
    }

    if (parsed.stitches.isEmpty())
        return fail("This VP3 file contains no stitch movements.");
    *document = std::move(parsed);
    return true;
}
