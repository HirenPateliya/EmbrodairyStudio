#include "jefreader.h"

#include <QFile>
#include <QPoint>
#include <QPointF>
#include <QtEndian>

#include <utility>

#include <utility>

namespace
{
int signedByte(unsigned char value)
{
    return value < 0x80 ? value : static_cast<int>(value) - 0x100;
}

QPointF jefPoint(const QPoint &point)
{
    constexpr qreal PixelsPerUnit = 96.0 / 254.0;
    return QPointF(point.x() * PixelsPerUnit,
                   -point.y() * PixelsPerUnit);
}
}

bool JefReader::read(const QString &path, DstDocument *document,
                     QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };
    if (!document)
        return fail("No destination was provided for the JEF data.");

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(file.errorString());
    const QByteArray bytes = file.readAll();
    constexpr qsizetype HeaderMinimum = 116;
    constexpr qsizetype MaximumFileSize = 50 * 1024 * 1024;
    if (bytes.size() < HeaderMinimum || bytes.size() > MaximumFileSize)
        return fail("This is not a valid Janome JEF file.");

    const quint32 stitchOffset = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar *>(bytes.constData()));
    const quint32 colorCount = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar *>(bytes.constData() + 24));
    if (colorCount > 255 || stitchOffset < HeaderMinimum + colorCount * 4u ||
        stitchOffset >= static_cast<quint32>(bytes.size()))
    {
        return fail("The JEF header contains an invalid stitch offset or color count.");
    }

    DstDocument parsed;
    QPoint position(0, 0);
    bool foundEnd = false;
    qsizetype offset = static_cast<qsizetype>(stitchOffset);
    constexpr int MaximumStitches = 1000000;
    while (offset + 2 <= bytes.size())
    {
        const auto *record = reinterpret_cast<const unsigned char *>(
            bytes.constData() + offset);
        offset += 2;
        if (record[0] != 0x80)
        {
            const QPoint next = position + QPoint(
                signedByte(record[0]), -signedByte(record[1]));
            if (parsed.stitches.size() >= MaximumStitches)
                return fail("This JEF file exceeds the preview limit of one million stitches.");
            parsed.stitches.append(QLineF(jefPoint(position), jefPoint(next)));
            parsed.stitchColors.append(parsed.colorChanges);
            ++parsed.stitchCount;
            position = next;
            continue;
        }

        if (offset + 2 > bytes.size())
            return fail("The JEF file ends inside a control record.");
        const unsigned char control = record[1];
        const auto *deltaBytes = reinterpret_cast<const unsigned char *>(
            bytes.constData() + offset);
        offset += 2;
        const QPoint delta(signedByte(deltaBytes[0]),
                           -signedByte(deltaBytes[1]));

        if (control == 0x10)
        {
            foundEnd = true;
            break;
        }
        if (control == 0x02) // Jump
        {
            position += delta;
            continue;
        }
        if (control == 0x01) // Color change
        {
            if (parsed.colorChanges >= 255)
                return fail("This JEF file has too many color-change stops.");
            ++parsed.colorChanges;
            continue;
        }
        return fail("This JEF file contains an unsupported control record.");
    }

    if (!foundEnd)
        return fail("The JEF file has no end-of-design record.");
    *document = std::move(parsed);
    return true;
}
