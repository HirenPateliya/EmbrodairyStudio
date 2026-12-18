#ifndef EMBROIDERYOBJECT_H
#define EMBROIDERYOBJECT_H

#include <QColor>
#include <QJsonObject>
#include <QLineF>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <QUuid>
#include <QVector>

class QGraphicsItem;

// Data shared by the canvas and future embroidery/stitching features.
struct EmbroideryObject
{
    enum class ShapeType { Rectangle, Ellipse, StitchOnly };
    enum class StitchType { Unassigned, Running, Satin, Fill };

    QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString name;
    ShapeType shapeType = ShapeType::Rectangle;
    QPointF position;
    QSizeF size;
    qreal rotation = 0.0;
    QColor outlineColor = Qt::black;
    qreal outlineWidth = 2.0;
    QColor threadColor = QColor(35, 85, 175);
    StitchType stitchType = StitchType::Unassigned;
    qreal runningStitchLength = 4.0;
    qreal satinWidth = 4.0;
    qreal fillStitchLength = 4.0;
    qreal fillRowSpacing = 4.0;
    qreal fillAngleDegrees = 0.0;
    QVector<QLineF> runningStitches;
    QVector<QLineF> satinStitches;
    QVector<QLineF> fillStitches;
    // One ordered machine-color layer per DST color sequence entry.
    QVector<QVector<QLineF>> importedStitchLayers;

    QJsonObject toJson() const;
    static EmbroideryObject fromJson(const QJsonObject &json);
    static EmbroideryObject capture(const QGraphicsItem *item);
    void storeOn(QGraphicsItem *item) const;
    static void syncFromItem(QGraphicsItem *item);
};

#endif // EMBROIDERYOBJECT_H
