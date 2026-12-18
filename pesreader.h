#ifndef PESREADER_H
#define PESREADER_H

#include "dstreader.h"

class PesReader
{
public:
    static bool read(const QString &path, DstDocument *document,
                     QString *errorMessage = nullptr);
};

#endif // PESREADER_H
