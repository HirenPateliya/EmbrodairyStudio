#include "wilcomembreader.h"

#include <QFile>
#include <QSet>
#include <QVector>
#include <QtEndian>

#include <utility>

namespace
{
constexpr quint32 FreeSector = 0xFFFFFFFF;
constexpr quint32 EndOfChain = 0xFFFFFFFE;

quint32 readU32(const QByteArray &data, qsizetype offset)
{
    if (offset < 0 || offset + 4 > data.size())
        return FreeSector;
    return qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar *>(data.constData() + offset));
}

quint64 readU64(const QByteArray &data, qsizetype offset)
{
    if (offset < 0 || offset + 8 > data.size())
        return 0;
    return qFromLittleEndian<quint64>(
        reinterpret_cast<const uchar *>(data.constData() + offset));
}

class CompoundFile
{
public:
    explicit CompoundFile(QByteArray bytes) : data(std::move(bytes)) {}

    bool open(QString *error)
    {
        static const QByteArray signature =
            QByteArray::fromHex("D0CF11E0A1B11AE1");
        if (!data.startsWith(signature) || data.size() < 512)
            return fail(error, "The file is not a valid compound document.");

        const quint16 sectorShift = qFromLittleEndian<quint16>(
            reinterpret_cast<const uchar *>(data.constData() + 30));
        const quint16 miniSectorShift = qFromLittleEndian<quint16>(
            reinterpret_cast<const uchar *>(data.constData() + 32));
        if ((sectorShift != 9 && sectorShift != 12) || miniSectorShift != 6)
            return fail(error, "This compound document uses unsupported sectors.");

        sectorSize = 1u << sectorShift;
        miniSectorSize = 1u << miniSectorShift;
        if (data.size() < static_cast<qsizetype>(sectorSize))
            return fail(error, "The compound document header is truncated.");

        const quint32 fatCount = readU32(data, 44);
        const quint32 firstDirectory = readU32(data, 48);
        miniStreamCutoff = readU32(data, 56);
        const quint32 firstMiniFat = readU32(data, 60);
        const quint32 miniFatCount = readU32(data, 64);
        const quint32 firstDifat = readU32(data, 68);
        const quint32 difatCount = readU32(data, 72);

        QVector<quint32> fatSectors;
        for (qsizetype i = 0; i < 109; ++i)
        {
            const quint32 sector = readU32(data, 76 + i * 4);
            if (sector != FreeSector)
                fatSectors.append(sector);
        }

        quint32 difatSector = firstDifat;
        const quint32 difatEntries = sectorSize / 4 - 1;
        for (quint32 n = 0; n < difatCount && difatSector != EndOfChain; ++n)
        {
            const QByteArray block = readSector(difatSector);
            if (block.isEmpty())
                return fail(error, "The compound document DIFAT is truncated.");
            for (quint32 i = 0; i < difatEntries; ++i)
            {
                const quint32 sector = readU32(block, i * 4);
                if (sector != FreeSector)
                    fatSectors.append(sector);
            }
            difatSector = readU32(block, difatEntries * 4);
        }
        if (fatSectors.size() < static_cast<qsizetype>(fatCount))
            return fail(error, "The compound document FAT is incomplete.");
        fatSectors.resize(static_cast<qsizetype>(fatCount));

        for (quint32 sector : fatSectors)
        {
            const QByteArray block = readSector(sector);
            if (block.isEmpty())
                return fail(error, "The compound document FAT is truncated.");
            for (quint32 i = 0; i < sectorSize / 4; ++i)
                fat.append(readU32(block, i * 4));
        }

        const QByteArray directoryBytes = readChain(firstDirectory, fat);
        if (directoryBytes.isEmpty())
            return fail(error, "The compound document directory is missing.");
        parseDirectory(directoryBytes);

        const Entry *root = nullptr;
        for (const Entry &entry : entries)
        {
            if (entry.type == 5)
            {
                root = &entry;
                break;
            }
        }
        if (!root)
            return fail(error, "The compound document has no root storage.");
        miniStream = readChain(root->startSector, fat).left(
            static_cast<qsizetype>(root->size));

        if (miniFatCount > 0 && firstMiniFat != EndOfChain)
        {
            const QByteArray miniFatBytes = readChain(firstMiniFat, fat).left(
                static_cast<qsizetype>(miniFatCount) * sectorSize);
            for (qsizetype offset = 0; offset + 4 <= miniFatBytes.size(); offset += 4)
                miniFat.append(readU32(miniFatBytes, offset));
        }
        return true;
    }

    QByteArray stream(const QString &name) const
    {
        for (const Entry &entry : entries)
        {
            if (entry.type != 2 || entry.name.compare(name, Qt::CaseInsensitive) != 0)
                continue;
            if (entry.size > static_cast<quint64>(data.size()))
                return {};
            QByteArray result;
            if (entry.size < miniStreamCutoff)
                result = readMiniChain(entry.startSector);
            else
                result = readChain(entry.startSector, fat);
            return result.left(static_cast<qsizetype>(entry.size));
        }
        return {};
    }

private:
    struct Entry
    {
        QString name;
        quint8 type = 0;
        quint32 startSector = EndOfChain;
        quint64 size = 0;
    };

    QByteArray data;
    QVector<quint32> fat;
    QVector<quint32> miniFat;
    QVector<Entry> entries;
    QByteArray miniStream;
    quint32 sectorSize = 512;
    quint32 miniSectorSize = 64;
    quint32 miniStreamCutoff = 4096;

    static bool fail(QString *error, const QString &message)
    {
        if (error)
            *error = message;
        return false;
    }

    QByteArray readSector(quint32 sector) const
    {
        const quint64 offset = sectorSize +
            static_cast<quint64>(sector) * sectorSize;
        if (offset + sectorSize > static_cast<quint64>(data.size()))
            return {};
        return data.mid(static_cast<qsizetype>(offset), sectorSize);
    }

    QByteArray readChain(quint32 start, const QVector<quint32> &table) const
    {
        QByteArray result;
        QSet<quint32> visited;
        quint32 sector = start;
        const quint64 maxSectors =
            (static_cast<quint64>(data.size()) / sectorSize) + 1;
        while (sector != EndOfChain && sector != FreeSector &&
               sector < table.size() && !visited.contains(sector) &&
               visited.size() < maxSectors)
        {
            visited.insert(sector);
            const QByteArray block = readSector(sector);
            if (block.isEmpty())
                return {};
            result.append(block);
            sector = table.at(static_cast<qsizetype>(sector));
        }
        return result;
    }

    void parseDirectory(const QByteArray &bytes)
    {
        for (qsizetype offset = 0; offset + 128 <= bytes.size(); offset += 128)
        {
            const quint16 nameBytes = qFromLittleEndian<quint16>(
                reinterpret_cast<const uchar *>(bytes.constData() + offset + 64));
            Entry entry;
            if (nameBytes >= 2 && nameBytes <= 64)
            {
                const QString encoded = QString::fromUtf16(
                    reinterpret_cast<const char16_t *>(bytes.constData() + offset),
                    (nameBytes / 2) - 1);
                entry.name = encoded;
            }
            entry.type = static_cast<quint8>(bytes.at(offset + 66));
            entry.startSector = readU32(bytes, offset + 116);
            entry.size = readU64(bytes, offset + 120);
            entries.append(entry);
        }
    }

    QByteArray readMiniChain(quint32 start) const
    {
        QByteArray result;
        QSet<quint32> visited;
        quint32 sector = start;
        const quint64 maxSectors =
            (static_cast<quint64>(miniStream.size()) / miniSectorSize) + 1;
        while (sector != EndOfChain && sector != FreeSector &&
               sector < miniFat.size() && !visited.contains(sector) &&
               visited.size() < maxSectors)
        {
            visited.insert(sector);
            const quint64 offset = static_cast<quint64>(sector) * miniSectorSize;
            if (offset + miniSectorSize > static_cast<quint64>(miniStream.size()))
                return {};
            result.append(miniStream.mid(static_cast<qsizetype>(offset), miniSectorSize));
            sector = miniFat.at(static_cast<qsizetype>(sector));
        }
        return result;
    }
};
}

QImage WilcomEmbReader::loadPreview(const QString &path, QString *errorMessage)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        return {};
    }

    CompoundFile compound(file.readAll());
    if (!compound.open(errorMessage))
        return {};

    const QByteArray compressedIcon = compound.stream("DESIGN_ICON");
    if (compressedIcon.isEmpty())
    {
        if (errorMessage)
            *errorMessage = "The Wilcom file does not contain a readable design icon.";
        return {};
    }

    const QByteArray bitmap = qUncompress(compressedIcon);
    const QImage image = QImage::fromData(bitmap);
    if (image.isNull() && errorMessage)
        *errorMessage = "The Wilcom design icon could not be decompressed or decoded.";
    return image;
}
