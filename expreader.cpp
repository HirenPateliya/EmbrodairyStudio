#include "expreader.h"

#include <QFile>
#include <QPoint>
#include <QPointF>

#include <utility>

namespace
{
int signedByte(unsigned char value)
{
    return value < 0x80 ? value : static_cast<int>(value) - 0x100;
}

QPointF expPoint(const QPoint &point)
{
    constexpr qreal PixelsPerUnit = 96.0 / 254.0;
    return QPointF(point.x() * PixelsPerUnit,
                   -point.y() * PixelsPerUnit);
}
}

bool ExpReader::read(const QString &path, DstDocument *document,
                     QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };
    if (!document)
        return fail("No destination was provided for the EXP data.");

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(file.errorString());
    const QByteArray bytes = file.readAll();
    constexpr qsizetype MaximumFileSize = 50 * 1024 * 1024;
    if (bytes.isEmpty() || bytes.size() > MaximumFileSize ||
        bytes.size() % 2 != 0)
    {
        return fail("This is not a valid Melco EXP file.");
    }

    DstDocument parsed;
    QPoint position(0, 0);
    qsizetype offset = 0;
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
                return fail("This EXP file exceeds the preview limit of one million stitches.");
            parsed.stitches.append(QLineF(expPoint(position), expPoint(next)));
            parsed.stitchColors.append(parsed.colorChanges);
            ++parsed.stitchCount;
            position = next;
            continue;
        }

        const unsigned char control = record[1];
        if (offset + 2 > bytes.size())
            return fail("The EXP file ends before a control movement.");
        const auto *deltaBytes = reinterpret_cast<const unsigned char *>(
            bytes.constData() + offset);
        offset += 2;
        const QPoint delta(signedByte(deltaBytes[0]),
                           -signedByte(deltaBytes[1]));

        if (control == 0x80) // Trim; the following pair is a control payload.
            continue;
        if (control == 0x04) // Jump
        {
            position += delta;
            continue;
        }
        if (control == 0x01) // Color change
        {
            if (parsed.colorChanges >= 255)
                return fail("This EXP file has too many color-change stops.");
            ++parsed.colorChanges;
            position += delta;
            continue;
        }
        if (control == 0x02) // Non-standard stitch control seen in EXP files.
        {
            const QPoint next = position + delta;
            if (parsed.stitches.size() >= MaximumStitches)
                return fail("This EXP file exceeds the preview limit of one million stitches.");
            parsed.stitches.append(QLineF(expPoint(position), expPoint(next)));
            parsed.stitchColors.append(parsed.colorChanges);
            ++parsed.stitchCount;
            position = next;
            continue;
        }
        return fail("This EXP file contains an unsupported control record.");
    }

    *document = std::move(parsed);
    return true;
}
