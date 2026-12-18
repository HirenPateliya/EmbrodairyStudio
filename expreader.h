#ifndef EXPREADER_H
#define EXPREADER_H

#include "dstreader.h"

class ExpReader
{
public:
    static bool read(const QString &path, DstDocument *document,
                     QString *errorMessage = nullptr);
};

#endif // EXPREADER_H
