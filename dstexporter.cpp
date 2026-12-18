#include "dstexporter.h"

#include <QLineF>
#include <QSaveFile>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
constexpr int HeaderSize = 512;
constexpr int MaximumDelta = 121;
constexpr int StitchCommand = 0;
constexpr int JumpCommand = 1;
constexpr int ColorChangeCommand = 2;
constexpr int EndCommand = 3;
constexpr qreal DstUnitsPerPixel = 25.4 / 96.0 * 10.0;

struct DstPath
{
    QPointF start;
    QPointF end;
    QColor color;
};

struct DstPoint
{
    int x = 0;
    int y = 0; // Positive Y follows the canvas; the encoder flips it.
};

QPointF scenePoint(const EmbroideryObject &object, const QPointF &point)
{
    const QPointF origin(object.size.width() / 2.0,
                         object.size.height() / 2.0);
    const QPointF relative = point - origin;
    const qreal radians = qDegreesToRadians(object.rotation);
    const qreal cosine = qCos(radians);
    const qreal sine = qSin(radians);
    return object.position + origin + QPointF(
        relative.x() * cosine - relative.y() * sine,
        relative.x() * sine + relative.y() * cosine);
}

void appendPaths(
    QVector<DstPath> &paths,
    const EmbroideryObject &object,
    const QVector<QLineF> &stitches)
{
    for (const QLineF &stitch : stitches)
    {
        paths.append({scenePoint(object, stitch.p1()),
                      scenePoint(object, stitch.p2()),
                      object.threadColor});
    }
}

void appendImportedPaths(
    QVector<DstPath> &paths,
    const EmbroideryObject &object,
    const QVector<QLineF> &stitches,
    const QColor &color)
{
    const qreal radians = qDegreesToRadians(object.rotation);
    const qreal cosine = qCos(radians);
    const qreal sine = qSin(radians);
    const auto toScene = [&](const QPointF &point)
    {
        return object.position + QPointF(
            point.x() * cosine - point.y() * sine,
            point.x() * sine + point.y() * cosine);
    };
    for (const QLineF &stitch : stitches)
        paths.append({toScene(stitch.p1()), toScene(stitch.p2()), color});
}

QByteArray encodeRecord(int x, int y, int command)
{
    // Tajima DST stores signed X/Y deltas as base-3 weighted bits.
    y = -y;
    unsigned char b0 = 0;
    unsigned char b1 = 0;
    unsigned char b2 = 0;

    if (command == JumpCommand)
        b2 |= 0x80;
    if (command == StitchCommand || command == JumpCommand)
        b2 |= 0x03;

    if (x > 40) { b2 |= 0x04; x -= 81; }
    if (x < -40) { b2 |= 0x08; x += 81; }
    if (x > 13) { b1 |= 0x04; x -= 27; }
    if (x < -13) { b1 |= 0x08; x += 27; }
    if (x > 4) { b0 |= 0x04; x -= 9; }
    if (x < -4) { b0 |= 0x08; x += 9; }
    if (x > 1) { b1 |= 0x01; x -= 3; }
    if (x < -1) { b1 |= 0x02; x += 3; }
    if (x > 0) { b0 |= 0x01; --x; }
    if (x < 0) { b0 |= 0x02; ++x; }

    if (y > 40) { b2 |= 0x20; y -= 81; }
    if (y < -40) { b2 |= 0x10; y += 81; }
    if (y > 13) { b1 |= 0x20; y -= 27; }
    if (y < -13) { b1 |= 0x10; y += 27; }
    if (y > 4) { b0 |= 0x20; y -= 9; }
    if (y < -4) { b0 |= 0x10; y += 9; }
    if (y > 1) { b1 |= 0x80; y -= 3; }
    if (y < -1) { b1 |= 0x40; y += 3; }
    if (y > 0) { b0 |= 0x80; --y; }
    if (y < 0) { b0 |= 0x40; ++y; }

    if (command == ColorChangeCommand)
        b2 = 0xC3;
    else if (command == EndCommand)
        b2 = 0xF3;

    QByteArray record;
    record.reserve(3);
    record.append(static_cast<char>(b0));
    record.append(static_cast<char>(b1));
    record.append(static_cast<char>(b2));
    return record;
}

void appendMovement(
    QVector<QByteArray> &records,
    int dx,
    int dy,
    int command,
    qint64 *stitchCount)
{
    while (qAbs(dx) > MaximumDelta || qAbs(dy) > MaximumDelta)
    {
        const int stepX = qBound(-MaximumDelta, dx, MaximumDelta);
        const int stepY = qBound(-MaximumDelta, dy, MaximumDelta);
        records.append(encodeRecord(stepX, stepY, command));
        if (command == StitchCommand && stitchCount)
            ++(*stitchCount);
        dx -= stepX;
        dy -= stepY;
    }

    if (dx != 0 || dy != 0)
    {
        records.append(encodeRecord(dx, dy, command));
        if (command == StitchCommand && stitchCount)
            ++(*stitchCount);
    }
}

void appendHeaderLine(QByteArray &header, const QByteArray &line)
{
    header.append(line);
    header.append('\r');
}

QByteArray signedHeaderField(const char *key, int value)
{
    QByteArray field(key);
    field.append(value < 0 ? '-' : '+');
    field.append(QByteArray::number(qAbs(value)).rightJustified(5, ' '));
    return field;
}
}

bool DstExporter::write(
    const QString &path,
    const QString &designName,
    const QVector<EmbroideryObject> &objects,
    qint64 *stitchCount,
    int *colorChangeCount,
    QString *errorMessage)
{
    QVector<DstPath> paths;
    for (const EmbroideryObject &object : objects)
    {
        if (object.shapeType == EmbroideryObject::ShapeType::StitchOnly)
        {
            const QVector<QColor> palette = {
                QColor(30, 90, 180), QColor(220, 65, 65), QColor(35, 145, 90),
                QColor(150, 75, 180), QColor(225, 145, 25), QColor(30, 155, 165),
                QColor(100, 100, 100), QColor(205, 85, 145)};
            for (qsizetype layer = 0;
                 layer < object.importedStitchLayers.size(); ++layer)
            {
                appendImportedPaths(paths, object,
                    object.importedStitchLayers.at(layer),
                    palette.at(layer % palette.size()));
            }
            continue;
        }
        appendPaths(paths, object, object.runningStitches);
        appendPaths(paths, object, object.satinStitches);
        appendPaths(paths, object, object.fillStitches);
    }
    if (paths.isEmpty())
    {
        if (errorMessage)
            *errorMessage = "Generate stitches before exporting a DST file.";
        return false;
    }

    QPointF minimum = paths.first().start;
    QPointF maximum = minimum;
    for (const DstPath &pathItem : paths)
    {
        for (const QPointF &point : {pathItem.start, pathItem.end})
        {
            minimum.setX(qMin(minimum.x(), point.x()));
            minimum.setY(qMin(minimum.y(), point.y()));
            maximum.setX(qMax(maximum.x(), point.x()));
            maximum.setY(qMax(maximum.y(), point.y()));
        }
    }
    const QPointF designCenter = (minimum + maximum) / 2.0;

    QVector<DstPoint> starts;
    QVector<DstPoint> ends;
    starts.reserve(paths.size());
    ends.reserve(paths.size());
    int minX = 0;
    int maxX = 0;
    int minMachineY = 0;
    int maxMachineY = 0;
    bool firstPoint = true;
    const auto toDstPoint = [&](const QPointF &point)
    {
        return DstPoint{
            qRound((point.x() - designCenter.x()) * DstUnitsPerPixel),
            qRound((point.y() - designCenter.y()) * DstUnitsPerPixel)};
    };
    for (const DstPath &pathItem : paths)
    {
        const DstPoint start = toDstPoint(pathItem.start);
        const DstPoint end = toDstPoint(pathItem.end);
        starts.append(start);
        ends.append(end);
        for (const DstPoint &point : {start, end})
        {
            const int machineY = -point.y;
            if (firstPoint)
            {
                minX = maxX = point.x;
                minMachineY = maxMachineY = machineY;
                firstPoint = false;
            }
            else
            {
                minX = qMin(minX, point.x);
                maxX = qMax(maxX, point.x);
                minMachineY = qMin(minMachineY, machineY);
                maxMachineY = qMax(maxMachineY, machineY);
            }
        }
    }

    if (qMax(qMax(qAbs(minX), qAbs(maxX)),
             qMax(qAbs(minMachineY), qAbs(maxMachineY))) > 99999)
    {
        if (errorMessage)
            *errorMessage = "The design is too large for a DST header.";
        return false;
    }

    QVector<QByteArray> records;
    records.reserve(paths.size() * 3 + 1);
    DstPoint current;
    QColor previousColor;
    bool havePreviousColor = false;
    qint64 stitchesWritten = 0;
    int colorsChanged = 0;
    for (int i = 0; i < paths.size(); ++i)
    {
        if (havePreviousColor && paths[i].color != previousColor)
        {
            records.append(encodeRecord(0, 0, ColorChangeCommand));
            ++colorsChanged;
        }
        previousColor = paths[i].color;
        havePreviousColor = true;

        appendMovement(records, starts[i].x - current.x,
                       starts[i].y - current.y, JumpCommand, nullptr);
        current = starts[i];
        appendMovement(records, ends[i].x - current.x,
                       ends[i].y - current.y, StitchCommand,
                       &stitchesWritten);
        current = ends[i];
    }
    records.append(encodeRecord(0, 0, EndCommand));

    QByteArray header;
    QByteArray name = designName.toLatin1();
    for (char &character : name)
    {
        if (character == '\r' || character == '\n' || character == '\0')
            character = '_';
    }
    appendHeaderLine(header, QByteArray("LA:") + name.left(16).leftJustified(16, ' '));
    appendHeaderLine(header, QByteArray("ST:") +
                     QByteArray::number(stitchesWritten).rightJustified(7, ' '));
    appendHeaderLine(header, QByteArray("CO:") +
                     QByteArray::number(colorsChanged).rightJustified(3, ' '));
    appendHeaderLine(header, QByteArray("+X:") +
                     QByteArray::number(qMax(0, maxX)).rightJustified(5, ' '));
    appendHeaderLine(header, QByteArray("-X:") +
                     QByteArray::number(qMax(0, -minX)).rightJustified(5, ' '));
    appendHeaderLine(header, QByteArray("+Y:") +
                     QByteArray::number(qMax(0, maxMachineY)).rightJustified(5, ' '));
    appendHeaderLine(header, QByteArray("-Y:") +
                     QByteArray::number(qMax(0, -minMachineY)).rightJustified(5, ' '));
    appendHeaderLine(header, signedHeaderField("AX:", current.x));
    appendHeaderLine(header, signedHeaderField("AY:", -current.y));
    appendHeaderLine(header, signedHeaderField("MX:", 0));
    appendHeaderLine(header, signedHeaderField("MY:", 0));
    appendHeaderLine(header, QByteArray("PD:******"));
    header.append(static_cast<char>(0x1A));
    if (header.size() > HeaderSize)
    {
        if (errorMessage)
            *errorMessage = "The DST header could not be created.";
        return false;
    }
    header.append(QByteArray(HeaderSize - header.size(), ' '));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        return false;
    }
    if (file.write(header) != header.size())
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        file.cancelWriting();
        return false;
    }
    for (const QByteArray &record : records)
    {
        if (file.write(record) != record.size())
        {
            if (errorMessage)
                *errorMessage = file.errorString();
            file.cancelWriting();
            return false;
        }
    }
    if (!file.commit())
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        return false;
    }

    if (stitchCount)
        *stitchCount = stitchesWritten;
    if (colorChangeCount)
        *colorChangeCount = colorsChanged;
    return true;
}
