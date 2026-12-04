#include "stitchengine.h"

#include <QGraphicsItem>
#include <QGraphicsPathItem>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>
#include <QPainterPath>
#include <QPen>
#include <QtMath>
#include <cmath>

namespace
{
constexpr int RunningPreviewRole = 0x1001;
constexpr int FillPreviewRole = 0x1002;

QPointF pointAtDistance(
    const QVector<QPointF> &boundary,
    qreal distance,
    qreal perimeter
    )
{
    if (boundary.size() < 2 || perimeter <= 0.0)
        return {};

    distance = std::fmod(distance, perimeter);
    if (distance < 0.0)
        distance += perimeter;

    qreal traversed = 0.0;
    for (int i = 1; i < boundary.size(); ++i)
    {
        const QLineF segment(boundary[i - 1], boundary[i]);
        const qreal length = segment.length();
        if (length > 0.0 && distance <= traversed + length)
        {
            const qreal fraction = (distance - traversed) / length;
            return boundary[i - 1] +
                   (boundary[i] - boundary[i - 1]) * fraction;
        }
        traversed += length;
    }
    return boundary.first();
}

QGraphicsPathItem *findPreview(QGraphicsItem *parent, int role)
{
    for (QGraphicsItem *child : parent->childItems())
    {
        if (child->data(role).toBool())
            return dynamic_cast<QGraphicsPathItem *>(child);
    }
    return nullptr;
}

void applyPreview(
    QGraphicsItem *parent,
    int role,
    const QVector<QLineF> &stitches,
    const QColor &color
    )
{
    QGraphicsPathItem *preview = findPreview(parent, role);
    if (stitches.isEmpty())
    {
        if (preview)
            preview->setVisible(false);
        return;
    }

    QPainterPath path;
    for (const QLineF &stitch : stitches)
    {
        path.moveTo(stitch.p1());
        path.lineTo(stitch.p2());
    }

    if (!preview)
    {
        preview = new QGraphicsPathItem(parent);
        preview->setData(role, true);
        preview->setAcceptedMouseButtons(Qt::NoButton);
        preview->setFlag(QGraphicsItem::ItemIsSelectable, false);
        preview->setFlag(QGraphicsItem::ItemIsMovable, false);
    }

    QPen pen(color);
    pen.setWidthF(1.0);
    pen.setCosmetic(true);
    pen.setCapStyle(Qt::FlatCap);
    preview->setPen(pen);
    preview->setBrush(Qt::NoBrush);
    preview->setPath(path);
    preview->setZValue(2.0);
    preview->setVisible(true);
}

void appendRunningLine(
    QVector<QLineF> &stitches,
    const QLineF &line,
    qreal maximumStitchLength
    )
{
    const qreal length = line.length();
    if (length <= 0.0 || maximumStitchLength <= 0.0)
        return;

    const int count = qMax(1, qCeil(length / maximumStitchLength));
    const qreal pitch = length / count;
    const qreal stitchLength = pitch * 0.72;
    const qreal gapOffset = (pitch - stitchLength) / 2.0;
    const QPointF delta = line.p2() - line.p1();

    for (int i = 0; i < count; ++i)
    {
        const qreal start = i * pitch + gapOffset;
        stitches.append(QLineF(
            line.p1() + delta * (start / length),
            line.p1() + delta * ((start + stitchLength) / length)));
    }
}
}

QVector<QLineF> StitchEngine::generateRunningOutline(
    const EmbroideryObject &object,
    qreal maximumStitchLength
    )
{
    QVector<QLineF> stitches;
    const qreal width = object.size.width();
    const qreal height = object.size.height();
    if (width <= 0.0 || height <= 0.0 || maximumStitchLength <= 0.0)
        return stitches;

    QVector<QPointF> boundary;
    if (object.shapeType == EmbroideryObject::ShapeType::Rectangle)
    {
        boundary = {
            QPointF(0.0, 0.0), QPointF(width, 0.0),
            QPointF(width, height), QPointF(0.0, height),
            QPointF(0.0, 0.0)
        };
    }
    else
    {
        constexpr int sampleCount = 720;
        const QPointF center(width / 2.0, height / 2.0);
        const qreal radiusX = width / 2.0;
        const qreal radiusY = height / 2.0;
        boundary.reserve(sampleCount + 1);
        for (int i = 0; i <= sampleCount; ++i)
        {
            constexpr qreal pi = 3.14159265358979323846;
            const qreal angle = (2.0 * pi * i) / sampleCount;
            boundary.append(QPointF(
                center.x() + radiusX * qCos(angle),
                center.y() + radiusY * qSin(angle)));
        }
    }

    qreal perimeter = 0.0;
    for (int i = 1; i < boundary.size(); ++i)
        perimeter += QLineF(boundary[i - 1], boundary[i]).length();
    if (perimeter <= 0.0)
        return stitches;

    const int count = qMax(1, qCeil(perimeter / maximumStitchLength));
    const qreal pitch = perimeter / count;
    const qreal stitchLength = pitch * 0.72;
    const qreal gapOffset = (pitch - stitchLength) / 2.0;
    stitches.reserve(count);

    for (int i = 0; i < count; ++i)
    {
        const qreal startDistance = i * pitch + gapOffset;
        stitches.append(QLineF(
            pointAtDistance(boundary, startDistance, perimeter),
            pointAtDistance(boundary, startDistance + stitchLength, perimeter)));
    }
    return stitches;
}

QVector<QLineF> StitchEngine::generateFill(
    const EmbroideryObject &object,
    qreal rowSpacing,
    qreal maximumStitchLength
    )
{
    QVector<QLineF> stitches;
    const qreal width = object.size.width();
    const qreal height = object.size.height();
    if (width <= 0.0 || height <= 0.0 ||
        rowSpacing <= 0.0 || maximumStitchLength <= 0.0)
    {
        return stitches;
    }

    const int rowCount = qMax(1, qCeil(height / rowSpacing));

    const auto rowLineAt = [&](int row, int rows)
    {
        const qreal spacing = height / rows;
        const qreal y = spacing * (row + 0.5);
        qreal left = 0.5;
        qreal right = width - 0.5;

        if (object.shapeType == EmbroideryObject::ShapeType::Ellipse)
        {
            const qreal centerY = height / 2.0;
            const qreal normalizedY = (y - centerY) / centerY;
            const qreal halfWidth = (width / 2.0) *
                qSqrt(qMax(0.0, 1.0 - normalizedY * normalizedY));
            left = width / 2.0 - halfWidth;
            right = width / 2.0 + halfWidth;
        }

        return QLineF(QPointF(left, y), QPointF(right, y));
    };

    for (int row = 0; row < rowCount; ++row)
    {
        const QLineF line = rowLineAt(row, rowCount);
        if (row % 2 == 0)
        {
            appendRunningLine(stitches, line, maximumStitchLength);
        }
        else
        {
            appendRunningLine(
                stitches, QLineF(line.p2(), line.p1()), maximumStitchLength);
        }
    }

    return stitches;
}

void StitchEngine::updatePreview(
    QGraphicsItem *item,
    const EmbroideryObject &object
    )
{
    if (!item)
        return;

    QPen outline(object.outlineColor);
    outline.setWidthF(object.outlineWidth);
    if (!object.runningStitches.isEmpty())
        outline = QPen(Qt::NoPen);

    if (auto *rect = dynamic_cast<QGraphicsRectItem *>(item))
        rect->setPen(outline);
    else if (auto *ellipse = dynamic_cast<QGraphicsEllipseItem *>(item))
        ellipse->setPen(outline);

    applyPreview(item, RunningPreviewRole,
                 object.runningStitches, object.threadColor);
    applyPreview(item, FillPreviewRole,
                 object.fillStitches, object.threadColor);
}
