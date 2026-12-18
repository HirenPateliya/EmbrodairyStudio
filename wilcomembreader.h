#ifndef WILCOMEMBREADER_H
#define WILCOMEMBREADER_H

#include <QImage>
#include <QString>

class WilcomEmbReader
{
public:
    // Reads the embedded icon only. It does not decode editable Wilcom data.
    static QImage loadPreview(const QString &path, QString *errorMessage = nullptr);
};

#endif // WILCOMEMBREADER_H
