#include "stitchengine.h"

#include <QGraphicsItem>
#include <QGraphicsPathItem>
#include <QGraphicsRectItem>
#include <QGraphicsEllipseItem>
#include <QPainterPath>
#include <QPen>
#include <QtMath>
#include <cmath>
#include <limits>

namespace
{
constexpr int RunningPreviewRole = 0x1001;
constexpr int FillPreviewRole = 0x1002;
constexpr int SatinPreviewRole = 0x1003;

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

QVector<QLineF> StitchEngine::generateSatinOutline(
    const EmbroideryObject &object,
    qreal maximumStitchLength,
    qreal satinWidth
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
        boundary.reserve(sampleCount + 1);
        for (int i = 0; i <= sampleCount; ++i)
        {
            constexpr qreal pi = 3.14159265358979323846;
            const qreal angle = (2.0 * pi * i) / sampleCount;
            boundary.append(QPointF(
                center.x() + (width / 2.0) * qCos(angle),
                center.y() + (height / 2.0) * qSin(angle)));
        }
    }

    qreal perimeter = 0.0;
    for (int i = 1; i < boundary.size(); ++i)
        perimeter += QLineF(boundary[i - 1], boundary[i]).length();
    if (perimeter <= 0.0)
        return stitches;

    const int count = qMax(1, qCeil(perimeter / maximumStitchLength));
    const qreal pitch = perimeter / count;
    const qreal effectiveSatinWidth = qMin(
        qMax(0.1, satinWidth), qMin(width, height) * 0.4);
    const QPointF center(width / 2.0, height / 2.0);
    stitches.reserve(count);

    for (int i = 0; i < count; ++i)
    {
        const qreal distance = (i + 0.5) * pitch;
        const QPointF edge = pointAtDistance(boundary, distance, perimeter);
        const QPointF before = pointAtDistance(
            boundary, distance - pitch * 0.25, perimeter);
        const QPointF after = pointAtDistance(
            boundary, distance + pitch * 0.25, perimeter);
        QPointF tangent = after - before;
        const qreal tangentLength = std::hypot(tangent.x(), tangent.y());
        if (tangentLength <= 0.0)
            continue;

        tangent /= tangentLength;
        QPointF inward(-tangent.y(), tangent.x());
        if (QPointF::dotProduct(inward, center - edge) < 0.0)
            inward = -inward;

        stitches.append(QLineF(edge, edge + inward * effectiveSatinWidth));
    }

    return stitches;
}

QVector<QLineF> StitchEngine::generateFill(
    const EmbroideryObject &object,
    qreal rowSpacing,
    qreal maximumStitchLength,
    qreal angleDegrees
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

    const qreal radians = qDegreesToRadians(angleDegrees);
    const QPointF direction(qCos(radians), qSin(radians));
    const QPointF normal(-direction.y(), direction.x());
    const QPointF center(width / 2.0, height / 2.0);
    const qreal halfWidth = qMax(0.0, width / 2.0 - 0.5);
    const qreal halfHeight = qMax(0.0, height / 2.0 - 0.5);

    qreal halfSpan = 0.0;
    qreal radiusX = halfWidth;
    qreal radiusY = halfHeight;
    if (object.shapeType == EmbroideryObject::ShapeType::Ellipse)
    {
        halfSpan = qSqrt(qPow(radiusX * normal.x(), 2.0) +
                         qPow(radiusY * normal.y(), 2.0));
    }
    else
    {
        halfSpan = qAbs(normal.x()) * halfWidth +
                   qAbs(normal.y()) * halfHeight;
    }

    if (halfSpan <= 0.0)
        return stitches;

    const qreal totalSpan = halfSpan * 2.0;
    const int rowCount = qMax(1, qCeil(totalSpan / rowSpacing));
    const qreal actualSpacing = totalSpan / rowCount;
    const qreal infinity = std::numeric_limits<qreal>::infinity();

    const auto clipAxis = [](qreal base, qreal directionComponent,
                             qreal minimum, qreal maximum,
                             qreal &start, qreal &end)
    {
        if (qAbs(directionComponent) < 1e-9)
            return base >= minimum && base <= maximum;

        qreal first = (minimum - base) / directionComponent;
        qreal last = (maximum - base) / directionComponent;
        if (first > last)
            qSwap(first, last);
        start = qMax(start, first);
        end = qMin(end, last);
        return start <= end;
    };

    for (int row = 0; row < rowCount; ++row)
    {
        const qreal offset = -halfSpan + actualSpacing * (row + 0.5);
        const QPointF rowOffset = normal * offset;
        qreal start = -infinity;
        qreal end = infinity;

        if (object.shapeType == EmbroideryObject::ShapeType::Rectangle)
        {
            const QPointF base = center + rowOffset;
            if (!clipAxis(base.x(), direction.x(), 0.5, width - 0.5,
                          start, end) ||
                !clipAxis(base.y(), direction.y(), 0.5, height - 0.5,
                          start, end))
            {
                continue;
            }
        }
        else
        {
            const qreal rx = qMax(radiusX, 0.001);
            const qreal ry = qMax(radiusY, 0.001);
            const qreal inverseRx2 = 1.0 / (rx * rx);
            const qreal inverseRy2 = 1.0 / (ry * ry);
            const qreal a = direction.x() * direction.x() * inverseRx2 +
                            direction.y() * direction.y() * inverseRy2;
            const qreal b = rowOffset.x() * direction.x() * inverseRx2 +
                            rowOffset.y() * direction.y() * inverseRy2;
            const qreal c = rowOffset.x() * rowOffset.x() * inverseRx2 +
                            rowOffset.y() * rowOffset.y() * inverseRy2;
            const qreal discriminant = b * b - a * (c - 1.0);
            if (discriminant < 0.0 || a <= 0.0)
                continue;

            const qreal root = qSqrt(discriminant);
            start = (-b - root) / a;
            end = (-b + root) / a;
        }

        QLineF line(center + rowOffset + direction * start,
                    center + rowOffset + direction * end);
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
    if (!object.runningStitches.isEmpty() || !object.satinStitches.isEmpty())
        outline = QPen(Qt::NoPen);

    if (auto *rect = dynamic_cast<QGraphicsRectItem *>(item))
        rect->setPen(outline);
    else if (auto *ellipse = dynamic_cast<QGraphicsEllipseItem *>(item))
        ellipse->setPen(outline);

    applyPreview(item, RunningPreviewRole,
                 object.runningStitches, object.threadColor);
    applyPreview(item, SatinPreviewRole,
                 object.satinStitches, object.threadColor);
    applyPreview(item, FillPreviewRole,
                 object.fillStitches, object.threadColor);
}
