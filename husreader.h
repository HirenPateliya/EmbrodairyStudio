#ifndef HUSREADER_H
#define HUSREADER_H

#include "dstreader.h"

class HusReader
{
public:
    static bool read(const QString &path, DstDocument *document,
                     QString *errorMessage = nullptr);
};

#endif // HUSREADER_H
