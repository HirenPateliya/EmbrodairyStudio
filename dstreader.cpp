#include "dstreader.h"

#include <QFile>
#include <QPoint>
#include <QPointF>

namespace
{
int signedBitPair(unsigned char byte, int positiveBit, int negativeBit,
                  int weight)
{
    int value = 0;
    if (byte & (1u << positiveBit)) value += weight;
    if (byte & (1u << negativeBit)) value -= weight;
    return value;
}

QPoint decodeDelta(const unsigned char *record)
{
    const int x = signedBitPair(record[0], 0, 1, 1) +
                  signedBitPair(record[1], 0, 1, 3) +
                  signedBitPair(record[0], 2, 3, 9) +
                  signedBitPair(record[1], 2, 3, 27) +
                  signedBitPair(record[2], 2, 3, 81);
    const int machineY = signedBitPair(record[0], 7, 6, 1) +
                         signedBitPair(record[1], 7, 6, 3) +
                         signedBitPair(record[0], 5, 4, 9) +
                         signedBitPair(record[1], 5, 4, 27) +
                         signedBitPair(record[2], 5, 4, 81);
    // Tajima units are 0.1 mm. Convert to 96-DPI canvas pixels and flip Y.
    return QPoint(x, machineY);
}
}

bool DstReader::read(const QString &path, DstDocument *document,
                     QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };
    if (!document)
        return fail("No destination was provided for the DST data.");

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(file.errorString());
    const QByteArray bytes = file.readAll();
    constexpr qsizetype HeaderSize = 512;
    constexpr qsizetype RecordSize = 3;
    constexpr qsizetype MaximumFileSize = 50 * 1024 * 1024;
    if (bytes.size() < HeaderSize + RecordSize ||
        bytes.size() > MaximumFileSize ||
        (bytes.size() - HeaderSize) % RecordSize != 0 ||
        !bytes.startsWith("LA:"))
    {
        return fail("This is not a valid Tajima DST file.");
    }

    DstDocument parsed;
    QPoint position(0, 0);
    bool foundEnd = false;
    const qsizetype recordCount = (bytes.size() - HeaderSize) / RecordSize;
    parsed.stitches.reserve(static_cast<int>(qMin<qsizetype>(recordCount, 1000000)));
    parsed.stitchColors.reserve(parsed.stitches.capacity());

    for (qsizetype offset = HeaderSize;
         offset + RecordSize <= bytes.size(); offset += RecordSize)
    {
        const auto *record = reinterpret_cast<const unsigned char *>(
            bytes.constData() + offset);
        const unsigned char command = record[2];
        if (command == 0xF3)
        {
            foundEnd = true;
            break;
        }
        if (command == 0xC3)
        {
            if (parsed.colorChanges >= 255)
                return fail("This DST file has too many color-change stops.");
            ++parsed.colorChanges;
            continue;
        }

        const QPoint delta = decodeDelta(record);
        const QPoint next = position + delta;
        if (command & 0x80)
        {
            position = next;
            continue;
        }

        if (parsed.stitches.size() >= 1000000)
            return fail("This DST file exceeds the preview limit of one million stitches.");
        constexpr qreal PixelsPerDstUnit = 96.0 / 254.0;
        const QPointF start(position.x() * PixelsPerDstUnit,
                            -position.y() * PixelsPerDstUnit);
        const QPointF end(next.x() * PixelsPerDstUnit,
                          -next.y() * PixelsPerDstUnit);
        parsed.stitches.append(QLineF(start, end));
        parsed.stitchColors.append(parsed.colorChanges);
        ++parsed.stitchCount;
        position = next;
    }

    if (!foundEnd)
        return fail("The DST file has no end-of-design record.");
    *document = std::move(parsed);
    return true;
}
