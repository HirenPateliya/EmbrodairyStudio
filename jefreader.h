#ifndef JEFREADER_H
#define JEFREADER_H

#include "dstreader.h"

class JefReader
{
public:
    static bool read(const QString &path, DstDocument *document,
                     QString *errorMessage = nullptr);
};

#endif // JEFREADER_H
