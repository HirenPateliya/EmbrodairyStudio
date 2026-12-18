#ifndef VP3READER_H
#define VP3READER_H

#include "dstreader.h"

class Vp3Reader
{
public:
    static bool read(const QString &path, DstDocument *document,
                     QString *errorMessage = nullptr);
};

#endif // VP3READER_H
