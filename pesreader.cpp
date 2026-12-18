#include "pesreader.h"

#include <QFile>
#include <QPoint>
#include <QPointF>
#include <QtEndian>

#include <algorithm>
#include <limits>
#include <utility>

namespace
{
int signed7(unsigned char value)
{
    return value > 63 ? static_cast<int>(value) - 128 : value;
}

int signed12(unsigned int value)
{
    value &= 0x0FFF;
    return value > 0x07FF ? static_cast<int>(value) - 0x1000
                          : static_cast<int>(value);
}

QPointF pecPoint(const QPoint &point)
{
    constexpr qreal PixelsPerUnit = 96.0 / 254.0;
    return QPointF(point.x() * PixelsPerUnit,
                   -point.y() * PixelsPerUnit);
}

quint32 read24le(const QByteArray &data, qsizetype offset)
{
    if (offset < 0 || offset + 3 > data.size())
        return std::numeric_limits<quint32>::max();
    const auto *p = reinterpret_cast<const unsigned char *>(
        data.constData() + offset);
    return quint32(p[0]) | (quint32(p[1]) << 8) | (quint32(p[2]) << 16);
}
}

bool PesReader::read(const QString &path, DstDocument *document,
                     QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };
    if (!document)
        return fail("No destination was provided for the PES data.");

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(file.errorString());
    const QByteArray bytes = file.readAll();
    constexpr qsizetype MaximumFileSize = 50 * 1024 * 1024;
    if (bytes.size() < 32 || bytes.size() > MaximumFileSize ||
        (!bytes.startsWith("#PES") && !bytes.startsWith("#PEC")))
    {
        return fail("This is not a supported Brother PES/PEC file.");
    }

    // Standalone PEC starts with its block; PES stores the PEC offset directly
    // after its eight-byte version signature.
    qsizetype marker = 0;
    if (!bytes.startsWith("#PEC0001"))
    {
        if (bytes.size() < 12)
            return fail("The PES header is truncated.");
        const quint32 pecOffset = qFromLittleEndian<quint32>(
            reinterpret_cast<const uchar *>(bytes.constData() + 8));
        if (pecOffset > static_cast<quint32>(bytes.size() - 8))
            return fail("The PES file contains an invalid PEC block offset.");
        marker = static_cast<qsizetype>(pecOffset);
        if (bytes.mid(marker, 8) != "#PEC0001")
            return fail("The PES file has no supported PEC stitch block.");
    }
    qsizetype cursor = marker + 8;
    const auto require = [&](qsizetype count)
    {
        return count >= 0 && cursor <= bytes.size() - count;
    };
    if (!require(3 + 16 + 15 + 2 + 12 + 1))
        return fail("The PEC stitch block header is truncated.");

    cursor += 3; // LA:
    cursor += 16; // design label
    cursor += 15; // reserved/header bytes
    const int iconStride = static_cast<unsigned char>(bytes.at(cursor++));
    const int iconHeight = static_cast<unsigned char>(bytes.at(cursor++));
    cursor += 12;
    const int pecColorChanges = static_cast<unsigned char>(bytes.at(cursor++));
    const int paletteEntries = pecColorChanges + 1;
    if (!require(paletteEntries))
        return fail("The PEC color table is truncated.");
    cursor += paletteEntries;

    const qint64 headerSkip = qint64(0x1D0) - pecColorChanges;
    if (headerSkip < 0 || !require(headerSkip + 3 + 0x0B))
        return fail("The PEC stitch block offset is invalid.");
    cursor += static_cast<qsizetype>(headerSkip);
    const quint32 stitchBlockLength = read24le(bytes, cursor);
    cursor += 3;
    if (stitchBlockLength < 5 || stitchBlockLength >
        static_cast<quint32>(bytes.size()))
    {
        return fail("The PEC stitch block length is invalid.");
    }
    const qint64 end64 = qint64(cursor) + stitchBlockLength - 5;
    if (end64 <= cursor || end64 > bytes.size())
        return fail("The PEC stitch block extends beyond the file.");
    const qsizetype stitchEnd = static_cast<qsizetype>(end64);
    cursor += 0x0B;
    if (cursor >= stitchEnd)
        return fail("The PEC stitch block contains no movement data.");

    DstDocument parsed;
    QPoint position(0, 0);
    bool foundEnd = false;
    constexpr int MaximumStitches = 1000000;
    while (cursor + 2 <= stitchEnd)
    {
        const auto *pair = reinterpret_cast<const unsigned char *>(
            bytes.constData() + cursor);
        cursor += 2;
        const unsigned char first = pair[0];
        const unsigned char second = pair[1];
        if (first == 0xFF && second == 0x00)
        {
            foundEnd = true;
            break;
        }
        if (first == 0xFE && second == 0xB0)
        {
            if (cursor >= stitchEnd || parsed.colorChanges >= 255)
                return fail("The PEC color-change record is invalid.");
            ++cursor; // PEC color-change payload byte
            ++parsed.colorChanges;
            continue;
        }

        bool jump = false;
        bool trim = false;
        int dx = 0;
        int dy = 0;
        if (first & 0x80)
        {
            jump = (first & 0x10) != 0;
            trim = (first & 0x20) != 0;
            dx = signed12((unsigned(first) << 8) | second);
            if (cursor >= stitchEnd)
                return fail("The PEC long movement is truncated.");
            const unsigned char yHigh = static_cast<unsigned char>(bytes.at(cursor++));
            if (yHigh & 0x80)
            {
                if (cursor >= stitchEnd)
                    return fail("The PEC long Y movement is truncated.");
                dy = signed12((unsigned(yHigh) << 8) |
                              static_cast<unsigned char>(bytes.at(cursor++)));
            }
            else
            {
                dy = signed7(yHigh);
            }
        }
        else
        {
            dx = signed7(first);
            if (second & 0x80)
            {
                jump = (second & 0x10) != 0;
                trim = (second & 0x20) != 0;
                if (cursor >= stitchEnd)
                    return fail("The PEC long Y movement is truncated.");
                dy = signed12((unsigned(second) << 8) |
                              static_cast<unsigned char>(bytes.at(cursor++)));
            }
            else
            {
                dy = signed7(second);
            }
        }

        const QPoint next = position + QPoint(dx, dy);
        if (jump)
        {
            position = next;
            continue;
        }
        if (trim)
        {
            position = next;
            continue;
        }
        if (parsed.stitches.size() >= MaximumStitches)
            return fail("This PES file exceeds the preview limit of one million stitches.");
        parsed.stitches.append(QLineF(pecPoint(position), pecPoint(next)));
        parsed.stitchColors.append(parsed.colorChanges);
        ++parsed.stitchCount;
        position = next;
    }

    if (!foundEnd)
        return fail("The PEC stitch block has no end marker.");
    *document = std::move(parsed);
    return true;
}
