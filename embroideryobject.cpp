#include "embroideryobject.h"
#include "stitchengine.h"

#include <QGraphicsEllipseItem>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QJsonDocument>
#include <QJsonArray>
#include <QPen>

namespace
{
constexpr int EmbroideryObjectJsonRole = 0x1000;

QString shapeName(EmbroideryObject::ShapeType type)
{
    switch (type)
    {
    case EmbroideryObject::ShapeType::Rectangle: return "rectangle";
    case EmbroideryObject::ShapeType::Ellipse: return "ellipse";
    case EmbroideryObject::ShapeType::StitchOnly: return "stitchOnly";
    }
    return "rectangle";
}

EmbroideryObject::ShapeType shapeFromName(const QString &name)
{
    if (name == "ellipse")
        return EmbroideryObject::ShapeType::Ellipse;
    if (name == "stitchOnly")
        return EmbroideryObject::ShapeType::StitchOnly;
    return EmbroideryObject::ShapeType::Rectangle;
}

QString stitchName(EmbroideryObject::StitchType type)
{
    switch (type)
    {
    case EmbroideryObject::StitchType::Running: return "running";
    case EmbroideryObject::StitchType::Satin: return "satin";
    case EmbroideryObject::StitchType::Fill: return "fill";
    case EmbroideryObject::StitchType::Unassigned: return "unassigned";
    }
    return "unassigned";
}

EmbroideryObject::StitchType stitchFromName(const QString &name)
{
    if (name == "running") return EmbroideryObject::StitchType::Running;
    if (name == "satin") return EmbroideryObject::StitchType::Satin;
    if (name == "fill") return EmbroideryObject::StitchType::Fill;
    return EmbroideryObject::StitchType::Unassigned;
}

void readGraphicsGeometry(
    const QGraphicsItem *item,
    EmbroideryObject &object
    )
{
    if (!item)
        return;

    object.position = item->pos();
    object.rotation = item->rotation();

    if (const auto *rect = dynamic_cast<const QGraphicsRectItem *>(item))
    {
        object.shapeType = EmbroideryObject::ShapeType::Rectangle;
        object.size = rect->rect().size();
        if (rect->pen().style() != Qt::NoPen)
        {
            object.outlineColor = rect->pen().color();
            object.outlineWidth = rect->pen().widthF();
        }
    }
    else if (const auto *ellipse =
             dynamic_cast<const QGraphicsEllipseItem *>(item))
    {
        object.shapeType = EmbroideryObject::ShapeType::Ellipse;
        object.size = ellipse->rect().size();
        if (ellipse->pen().style() != Qt::NoPen)
        {
            object.outlineColor = ellipse->pen().color();
            object.outlineWidth = ellipse->pen().widthF();
        }
    }

    const QString itemName = item->data(0).toString();
    if (!itemName.isEmpty())
        object.name = itemName;
}
}

QJsonObject EmbroideryObject::toJson() const
{
    const auto toArray = [](const QVector<QLineF> &lines)
    {
        QJsonArray array;
        for (const QLineF &line : lines)
        {
            array.append(QJsonArray{
                line.x1(), line.y1(), line.x2(), line.y2()
            });
        }
        return array;
    };

    QJsonArray importedLayers;
    for (const QVector<QLineF> &layer : importedStitchLayers)
        importedLayers.append(toArray(layer));

    return {
        {"id", id}, {"name", name}, {"shapeType", shapeName(shapeType)},
        {"x", position.x()}, {"y", position.y()},
        {"width", size.width()}, {"height", size.height()},
        {"rotation", rotation},
        {"outlineColor", outlineColor.name(QColor::HexArgb)},
        {"outlineWidth", outlineWidth},
        {"threadColor", threadColor.name(QColor::HexArgb)},
        {"stitchType", stitchName(stitchType)},
        {"runningStitchLength", runningStitchLength},
        {"satinWidth", satinWidth},
        {"fillStitchLength", fillStitchLength},
        {"fillRowSpacing", fillRowSpacing},
        {"fillAngleDegrees", fillAngleDegrees},
        {"runningStitches", toArray(runningStitches)},
        {"satinStitches", toArray(satinStitches)},
        {"fillStitches", toArray(fillStitches)},
        {"importedStitchLayers", importedLayers}
    };
}

EmbroideryObject EmbroideryObject::fromJson(const QJsonObject &json)
{
    EmbroideryObject object;
    object.id = json.value("id").toString(object.id);
    object.name = json.value("name").toString();
    object.shapeType = shapeFromName(json.value("shapeType").toString());
    object.position = QPointF(
        json.value("x").toDouble(), json.value("y").toDouble());
    object.size = QSizeF(
        json.value("width").toDouble(), json.value("height").toDouble());
    object.rotation = json.value("rotation").toDouble();

    const QColor savedOutlineColor(
        json.value("outlineColor").toString());
    if (savedOutlineColor.isValid())
        object.outlineColor = savedOutlineColor;
    object.outlineWidth = json.value("outlineWidth").toDouble(2.0);

    const QColor color(json.value("threadColor").toString());
    if (color.isValid())
        object.threadColor = color;

    object.stitchType = stitchFromName(
        json.value("stitchType").toString());
    object.runningStitchLength = json.value(
        "runningStitchLength").toDouble(4.0);
    object.satinWidth = json.value("satinWidth").toDouble(4.0);
    object.fillStitchLength = json.value(
        "fillStitchLength").toDouble(4.0);
    object.fillRowSpacing = json.value(
        "fillRowSpacing").toDouble(4.0);
    object.fillAngleDegrees = json.value(
        "fillAngleDegrees").toDouble(0.0);
    const auto fromArray = [](const QJsonArray &array)
    {
        QVector<QLineF> lines;
        for (const QJsonValue &value : array)
        {
            const QJsonArray coordinates = value.toArray();
            if (coordinates.size() == 4)
            {
                lines.append(QLineF(
                    coordinates[0].toDouble(), coordinates[1].toDouble(),
                    coordinates[2].toDouble(), coordinates[3].toDouble()));
            }
        }
        return lines;
    };

    object.runningStitches = fromArray(
        json.value("runningStitches").toArray());
    object.satinStitches = fromArray(
        json.value("satinStitches").toArray());
    object.fillStitches = fromArray(
        json.value("fillStitches").toArray());
    for (const QJsonValue &layer :
         json.value("importedStitchLayers").toArray())
    {
        object.importedStitchLayers.append(fromArray(layer.toArray()));
    }

    // Read the earlier single-list format without losing its preview.
    const QVector<QLineF> legacyStitches = fromArray(
        json.value("stitches").toArray());
    if (object.runningStitches.isEmpty() &&
        object.fillStitches.isEmpty() && !legacyStitches.isEmpty())
    {
        if (object.stitchType == StitchType::Fill)
            object.fillStitches = legacyStitches;
        else if (object.stitchType == StitchType::Satin)
            object.satinStitches = legacyStitches;
        else
            object.runningStitches = legacyStitches;
    }
    return object;
}

EmbroideryObject EmbroideryObject::capture(const QGraphicsItem *item)
{
    EmbroideryObject object;
    if (!item)
        return object;

    const QJsonDocument saved = QJsonDocument::fromJson(
        item->data(EmbroideryObjectJsonRole).toByteArray());
    if (saved.isObject())
        object = fromJson(saved.object());

    readGraphicsGeometry(item, object);
    if (object.name.isEmpty())
        object.name = "Untitled object";
    return object;
}

void EmbroideryObject::storeOn(QGraphicsItem *item) const
{
    if (!item)
        return;

    item->setData(0, name);
    item->setData(
        EmbroideryObjectJsonRole,
        QJsonDocument(toJson()).toJson(QJsonDocument::Compact));
}

void EmbroideryObject::syncFromItem(QGraphicsItem *item)
{
    if (!item)
        return;

    EmbroideryObject object = capture(item);
    if (object.stitchType == StitchType::Running ||
        !object.runningStitches.isEmpty())
    {
        object.runningStitches =
            StitchEngine::generateRunningOutline(
                object, object.runningStitchLength);
    }
    if (object.stitchType == StitchType::Satin ||
        !object.satinStitches.isEmpty())
    {
        object.satinStitches = StitchEngine::generateSatinOutline(
            object, object.runningStitchLength, object.satinWidth);
    }
    if (object.stitchType == StitchType::Fill ||
        !object.fillStitches.isEmpty())
    {
        object.fillStitches = StitchEngine::generateFill(
            object, object.fillRowSpacing, object.fillStitchLength,
            object.fillAngleDegrees);
    }
    object.storeOn(item);
    StitchEngine::updatePreview(item, object);
}
