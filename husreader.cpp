#include "husreader.h"

#include <QFile>
#include <QPointF>
#include <QtEndian>

#include <algorithm>
#include <utility>
#include <vector>

namespace
{
constexpr qsizetype MaximumFileSize = 50 * 1024 * 1024;
constexpr quint32 MaximumStitches = 1000000;
constexpr quint32 MaximumColors = 256;
constexpr qreal PixelsPerMachineUnit = 96.0 / 254.0;

quint16 readU16(const QByteArray &data, qsizetype offset)
{
    return qFromLittleEndian<quint16>(
        reinterpret_cast<const uchar *>(data.constData() + offset));
}

quint32 readU32(const QByteArray &data, qsizetype offset)
{
    return qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar *>(data.constData() + offset));
}

int signed8(unsigned char value)
{
    return value < 0x80 ? value : static_cast<int>(value) - 0x100;
}

class BitReader
{
public:
    explicit BitReader(const QByteArray &bytes) : data(bytes) {}

    bool read(int count, quint32 *value)
    {
        if (!value || count < 0 || count > 24 ||
            bitPosition + static_cast<quint64>(count) >
                static_cast<quint64>(data.size()) * 8)
        {
            return false;
        }
        quint32 result = 0;
        for (int i = 0; i < count; ++i)
        {
            const qsizetype byteIndex =
                static_cast<qsizetype>(bitPosition / 8);
            const int bitIndex = 7 - static_cast<int>(bitPosition % 8);
            const unsigned char byte = static_cast<unsigned char>(
                data.at(byteIndex));
            result = (result << 1) | ((byte >> bitIndex) & 1u);
            ++bitPosition;
        }
        *value = result;
        return true;
    }

    bool positionValid() const
    {
        return bitPosition <= static_cast<quint64>(data.size()) * 8;
    }

private:
    const QByteArray &data;
    quint64 bitPosition = 0;
};

class Huffman
{
public:
    static bool build(const std::vector<int> &lengths, int defaultSymbol,
                      Huffman *result)
    {
        if (!result)
            return false;
        result->defaultValue = defaultSymbol;
        result->entries.clear();
        int maxLength = 0;
        for (int length : lengths)
        {
            if (length < 0 || length > 16)
                return false;
            maxLength = qMax(maxLength, length);
        }
        if (maxLength == 0)
            return true;

        std::vector<quint32> counts(static_cast<size_t>(maxLength + 1), 0);
        for (int length : lengths)
        {
            if (length > 0)
                ++counts[static_cast<size_t>(length)];
        }
        std::vector<quint32> nextCode(static_cast<size_t>(maxLength + 1), 0);
        quint32 code = 0;
        for (int bits = 1; bits <= maxLength; ++bits)
        {
            code = (code + counts[static_cast<size_t>(bits - 1)]) << 1;
            nextCode[static_cast<size_t>(bits)] = code;
        }
        for (size_t symbol = 0; symbol < lengths.size(); ++symbol)
        {
            const int length = lengths[symbol];
            if (length == 0)
                continue;
            result->entries.push_back({
                nextCode[static_cast<size_t>(length)]++, length,
                static_cast<int>(symbol)});
        }
        return true;
    }

    bool decode(BitReader *bits, int *symbol) const
    {
        if (entries.empty())
        {
            if (!symbol)
                return false;
            *symbol = defaultValue;
            return true;
        }
        quint32 code = 0;
        for (int length = 1; length <= 16; ++length)
        {
            quint32 bit = 0;
            if (!bits->read(1, &bit))
                return false;
            code = (code << 1) | bit;
            for (const Entry &entry : entries)
            {
                if (entry.length == length && entry.code == code)
                {
                    *symbol = entry.symbol;
                    return true;
                }
            }
        }
        return false;
    }

private:
    struct Entry
    {
        quint32 code;
        int length;
        int symbol;
    };
    int defaultValue = 0;
    std::vector<Entry> entries;
};

bool readVariableLength(BitReader *bits, int *value)
{
    quint32 initial = 0;
    if (!bits->read(3, &initial))
        return false;
    int result = static_cast<int>(initial);
    if (result == 7)
    {
        for (int i = 0; i < 13; ++i)
        {
            quint32 bit = 0;
            if (!bits->read(1, &bit))
                return false;
            if (bit == 0)
                break;
            ++result;
        }
    }
    *value = result;
    return true;
}

bool readCharacterLengthHuffman(BitReader *bits, Huffman *table)
{
    quint32 count = 0;
    if (!bits->read(5, &count))
        return false;
    if (count == 0)
    {
        quint32 value = 0;
        if (!bits->read(5, &value))
            return false;
        return Huffman::build({}, static_cast<int>(value), table);
    }
    std::vector<int> lengths(count, 0);
    size_t index = 0;
    while (index < count)
    {
        if (index == 3)
        {
            quint32 skipped = 0;
            if (!bits->read(2, &skipped))
                return false;
            index += skipped;
            if (index >= count)
                break;
        }
        int length = 0;
        if (!readVariableLength(bits, &length))
            return false;
        lengths[index++] = length;
    }
    return Huffman::build(lengths, 8, table);
}

bool readCharacterHuffman(BitReader *bits, const Huffman &lengthTable,
                          Huffman *table)
{
    quint32 count = 0;
    if (!bits->read(9, &count))
        return false;
    if (count == 0)
    {
        quint32 value = 0;
        if (!bits->read(9, &value))
            return false;
        return Huffman::build({}, static_cast<int>(value), table);
    }
    if (count > 512)
        return false;
    std::vector<int> lengths(count, 0);
    size_t index = 0;
    while (index < count)
    {
        int code = 0;
        if (!lengthTable.decode(bits, &code))
            return false;
        size_t skip = 0;
        if (code == 0)
            skip = 1;
        else if (code == 1)
        {
            quint32 extra = 0;
            if (!bits->read(4, &extra))
                return false;
            skip = 3 + extra;
        }
        else if (code == 2)
        {
            quint32 extra = 0;
            if (!bits->read(9, &extra))
                return false;
            skip = 20 + extra;
        }
        else
        {
            const int length = code - 2;
            if (length > 16)
                return false;
            lengths[index++] = length;
            continue;
        }
        if (skip > count - index)
            return false;
        index += skip;
    }
    return Huffman::build(lengths, 0, table);
}

bool readDistanceHuffman(BitReader *bits, Huffman *table)
{
    quint32 count = 0;
    if (!bits->read(5, &count))
        return false;
    if (count == 0)
    {
        quint32 value = 0;
        if (!bits->read(5, &value))
            return false;
        return Huffman::build({}, static_cast<int>(value), table);
    }
    std::vector<int> lengths(count, 0);
    for (quint32 i = 0; i < count; ++i)
    {
        if (!readVariableLength(bits, &lengths[i]))
            return false;
    }
    return Huffman::build(lengths, 0, table);
}

bool decompressHus(const QByteArray &input, quint32 expectedSize,
                   QByteArray *output)
{
    if (!output || expectedSize > MaximumStitches)
        return false;
    BitReader bits(input);
    output->clear();
    output->reserve(static_cast<qsizetype>(expectedSize));
    qint64 blockElements = 0;
    while (output->size() < static_cast<qsizetype>(expectedSize))
    {
        if (--blockElements < 0)
        {
            quint32 blockCount = 0;
            if (!bits.read(16, &blockCount) || blockCount == 0)
                return false;
            blockElements = blockCount;
            Huffman lengthTable;
            Huffman characterTable;
            Huffman distanceTable;
            if (!readCharacterLengthHuffman(&bits, &lengthTable) ||
                !readCharacterHuffman(&bits, lengthTable, &characterTable) ||
                !readDistanceHuffman(&bits, &distanceTable))
            {
                return false;
            }
            // Keep the three tables for the whole block.
            while (blockElements > 0 &&
                   output->size() < static_cast<qsizetype>(expectedSize))
            {
                int token = 0;
                if (!characterTable.decode(&bits, &token))
                    return false;
                --blockElements;
                if (token <= 255)
                {
                    output->append(static_cast<char>(token));
                }
                else if (token == 510)
                {
                    return false;
                }
                else if (token > 255 && token < 510)
                {
                    int distanceSymbol = 0;
                    if (!distanceTable.decode(&bits, &distanceSymbol) ||
                        distanceSymbol < 0 || distanceSymbol > 30)
                    {
                        return false;
                    }
                    quint32 distance = 1;
                    if (distanceSymbol > 0)
                    {
                        quint32 extra = 0;
                        if (distanceSymbol > 1 &&
                            !bits.read(distanceSymbol - 1, &extra))
                        {
                            return false;
                        }
                        distance =
                            ((quint32(1) << (distanceSymbol - 1)) | extra) + 1;
                    }
                    const int length = token - 253;
                    if (distance == 0 ||
                        distance > static_cast<quint32>(output->size()))
                    {
                        return false;
                    }
                    for (int i = 0; i < length &&
                         output->size() < static_cast<qsizetype>(expectedSize);
                         ++i)
                    {
                        output->append(output->at(output->size() - distance));
                    }
                }
                else
                {
                    return false;
                }
            }
        }
    }
    return output->size() == static_cast<qsizetype>(expectedSize);
}
}

bool HusReader::read(const QString &path, DstDocument *document,
                     QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };
    if (!document)
        return fail("No destination was provided for the HUS data.");

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(file.errorString());
    const QByteArray bytes = file.readAll();
    constexpr qsizetype HeaderSize = 42;
    if (bytes.size() < HeaderSize || bytes.size() > MaximumFileSize)
        return fail("This is not a valid Husqvarna HUS file.");

    const quint32 stitchCount = readU32(bytes, 4);
    const quint32 colorCount = readU32(bytes, 8);
    const quint32 commandOffset = readU32(bytes, 20);
    const quint32 xOffset = readU32(bytes, 24);
    const quint32 yOffset = readU32(bytes, 28);
    const quint64 colorTableEnd = HeaderSize + quint64(colorCount) * 2;
    if (stitchCount == 0 || stitchCount > MaximumStitches ||
        colorCount == 0 || colorCount > MaximumColors ||
        colorTableEnd > bytes.size() || commandOffset < colorTableEnd ||
        commandOffset >= xOffset || xOffset >= yOffset ||
        yOffset >= static_cast<quint32>(bytes.size()))
    {
        return fail("The HUS header contains invalid counts or stream offsets.");
    }

    QByteArray commands;
    QByteArray xMovements;
    QByteArray yMovements;
    const QByteArray commandStream = bytes.mid(
        commandOffset, xOffset - commandOffset);
    const QByteArray xStream = bytes.mid(xOffset, yOffset - xOffset);
    const QByteArray yStream = bytes.mid(yOffset);
    if (!decompressHus(commandStream, stitchCount, &commands) ||
        !decompressHus(xStream, stitchCount, &xMovements) ||
        !decompressHus(yStream, stitchCount, &yMovements))
    {
        return fail("The compressed HUS stitch streams could not be decoded.");
    }

    DstDocument parsed;
    QPoint position;
    for (quint32 i = 0; i < stitchCount; ++i)
    {
        const unsigned char command =
            static_cast<unsigned char>(commands.at(static_cast<qsizetype>(i)));
        const int dx = signed8(static_cast<unsigned char>(
            xMovements.at(static_cast<qsizetype>(i))));
        const int dy = -signed8(static_cast<unsigned char>(
            yMovements.at(static_cast<qsizetype>(i))));
        const QPoint next = position + QPoint(dx, dy);
        if (command == 0x80) // Stitch
        {
            const QPointF start(position.x() * PixelsPerMachineUnit,
                                -position.y() * PixelsPerMachineUnit);
            const QPointF end(next.x() * PixelsPerMachineUnit,
                              -next.y() * PixelsPerMachineUnit);
            parsed.stitches.append(QLineF(start, end));
            parsed.stitchColors.append(parsed.colorChanges);
            ++parsed.stitchCount;
            position = next;
        }
        else if (command == 0x81 || command == 0x88) // Jump or trim
        {
            position = next;
        }
        else if (command == 0x84) // Color change
        {
            if (parsed.colorChanges + 1 >= static_cast<int>(colorCount))
                return fail("The HUS file has more color changes than its header allows.");
            ++parsed.colorChanges;
            position = next;
        }
        else if (command == 0x90) // End
        {
            break;
        }
        else
        {
            return fail("The HUS file contains an unsupported stitch command.");
        }
    }
    if (parsed.stitches.isEmpty())
        return fail("This HUS file contains no stitch movements.");
    *document = std::move(parsed);
    return true;
}
