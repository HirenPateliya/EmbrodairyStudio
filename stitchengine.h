#ifndef STITCHENGINE_H
#define STITCHENGINE_H

#include "embroideryobject.h"

#include <QLineF>
#include <QVector>

class QGraphicsItem;

class StitchEngine
{
public:
    static QVector<QLineF> generateRunningOutline(
        const EmbroideryObject &object,
        qreal maximumStitchLength = 4.0
        );

    static QVector<QLineF> generateSatinOutline(
        const EmbroideryObject &object,
        qreal maximumStitchLength = 4.0,
        qreal satinWidth = 4.0
        );

    static QVector<QLineF> generateFill(
        const EmbroideryObject &object,
        qreal rowSpacing = 4.0,
        qreal maximumStitchLength = 4.0,
        qreal angleDegrees = 0.0
        );

    static void updatePreview(
        QGraphicsItem *item,
        const EmbroideryObject &object
        );
};

#endif // STITCHENGINE_H
