#ifndef DSTREADER_H
#define DSTREADER_H

#include <QLineF>
#include <QVector>
#include <QString>

struct DstDocument
{
    QVector<QLineF> stitches;
    QVector<int> stitchColors;
    qint64 stitchCount = 0;
    int colorChanges = 0;
};

class DstReader
{
public:
    static bool read(const QString &path, DstDocument *document,
                     QString *errorMessage = nullptr);
};

#endif // DSTREADER_H
