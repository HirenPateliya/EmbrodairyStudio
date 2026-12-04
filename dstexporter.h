#ifndef DSTEXPORTER_H
#define DSTEXPORTER_H

#include "embroideryobject.h"

#include <QString>
#include <QVector>

class DstExporter
{
public:
    static bool write(
        const QString &path,
        const QString &designName,
        const QVector<EmbroideryObject> &objects,
        qint64 *stitchCount,
        int *colorChangeCount,
        QString *errorMessage
        );
};

#endif // DSTEXPORTER_H
