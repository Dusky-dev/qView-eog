#include "qvexif.h"

#include <QFile>
#include <QHash>

#include <cstdio>

namespace {

class TiffReader
{
public:
    explicit TiffReader(const QByteArray &data) : data(data)
    {
        if (data.size() < 8)
            return;
        if (data.startsWith("II"))
            little = true;
        else if (data.startsWith("MM"))
            little = false;
        else
            return;
        valid = u16(2) == 42;
    }

    bool valid = false;

    bool has(qint64 offset, qint64 length) const
    {
        return offset >= 0 && length >= 0 && offset + length <= data.size();
    }
    quint16 u16(qint64 offset) const
    {
        if (!has(offset, 2))
            return 0;
        const auto *p = reinterpret_cast<const uchar *>(data.constData() + offset);
        return little ? quint16(p[0] | (p[1] << 8)) : quint16((p[0] << 8) | p[1]);
    }
    quint32 u32(qint64 offset) const
    {
        if (!has(offset, 4))
            return 0;
        const auto *p = reinterpret_cast<const uchar *>(data.constData() + offset);
        return little ? quint32(p[0]) | (quint32(p[1]) << 8) | (quint32(p[2]) << 16)
                        | (quint32(p[3]) << 24)
                      : (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8)
                        | quint32(p[3]);
    }

    struct Entry
    {
        quint16 type = 0;
        quint32 count = 0;
        qint64 valueOffset = -1; // where the value's bytes are
    };

    // Entries of the IFD at offset, by tag. Bounds-checked; a bad IFD gives none.
    QHash<quint16, Entry> ifd(qint64 offset) const
    {
        QHash<quint16, Entry> entries;
        if (!has(offset, 2))
            return entries;
        const int count = u16(offset);
        if (!has(offset + 2, qint64(count) * 12))
            return entries;
        for (int i = 0; i < count; ++i) {
            const qint64 at = offset + 2 + qint64(i) * 12;
            Entry entry;
            entry.type = u16(at + 2);
            entry.count = u32(at + 4);
            const qint64 size = qint64(typeSize(entry.type)) * entry.count;
            if (size <= 0)
                continue;
            entry.valueOffset = size <= 4 ? at + 8 : qint64(u32(at + 8));
            if (!has(entry.valueOffset, size))
                continue;
            entries.insert(u16(at), entry);
        }
        return entries;
    }

    static int typeSize(quint16 type)
    {
        switch (type) {
        case 1: // BYTE
        case 2: // ASCII
        case 7: // UNDEFINED
            return 1;
        case 3: // SHORT
            return 2;
        case 4: // LONG
            return 4;
        case 5: // RATIONAL
        case 10: // SRATIONAL
            return 8;
        default:
            return 0;
        }
    }

    bool rational(const Entry &entry, double *value) const
    {
        if (entry.type != 5 || entry.count < 1)
            return false;
        const quint32 denominator = u32(entry.valueOffset + 4);
        if (denominator == 0)
            return false;
        *value = double(u32(entry.valueOffset)) / denominator;
        return true;
    }
    bool shortValue(const Entry &entry, quint16 *value) const
    {
        if (entry.count < 1)
            return false;
        if (entry.type == 3)
            *value = u16(entry.valueOffset);
        else if (entry.type == 4)
            *value = quint16(u32(entry.valueOffset));
        else
            return false;
        return true;
    }
    QString ascii(const Entry &entry) const
    {
        if (entry.type != 2)
            return QString();
        QByteArray bytes = data.mid(entry.valueOffset, entry.count);
        const int end = bytes.indexOf('\0');
        if (end >= 0)
            bytes.truncate(end);
        return QString::fromUtf8(bytes).trimmed();
    }

private:
    const QByteArray &data;
    bool little = true;
};

// The C library's printf, as libexif uses: it rounds halves to even, where Qt's asprintf
// does not (1/2.5 s is "1/2 sec.").
QString format(const char *format, double value)
{
    char text[64];
    std::snprintf(text, sizeof text, format, value);
    return QString::fromLatin1(text);
}

QString meteringName(quint16 mode)
{
    // libexif's names for MeteringMode.
    switch (mode) {
    case 0:
        return QStringLiteral("Unknown");
    case 1:
        return QStringLiteral("Average");
    case 2:
        return QStringLiteral("Center-weighted average");
    case 3:
        return QStringLiteral("Spot");
    case 4:
        return QStringLiteral("Multi spot");
    case 5:
        return QStringLiteral("Pattern");
    case 6:
        return QStringLiteral("Partial");
    case 255:
        return QStringLiteral("Other");
    default:
        return QStringLiteral("Internal error (unknown value %1)").arg(mode);
    }
}

} // namespace

QVExif QVExif::fromFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    // APP1 comes first in a JPEG and holds at most 64 KiB.
    return fromJpeg(file.read(128 * 1024));
}

QVExif QVExif::fromJpeg(const QByteArray &data)
{
    if (!data.startsWith("\xff\xd8"))
        return {};
    qint64 at = 2;
    while (at + 4 <= data.size()) {
        if (uchar(data.at(at)) != 0xff)
            return {};
        const uchar marker = uchar(data.at(at + 1));
        // Start of scan or end of image: no more metadata segments.
        if (marker == 0xda || marker == 0xd9)
            return {};
        const int length = (uchar(data.at(at + 2)) << 8) | uchar(data.at(at + 3));
        if (length < 2)
            return {};
        if (marker == 0xe1) {
            const QByteArray segment = data.mid(at + 4, length - 2);
            if (segment.startsWith(QByteArray("Exif\0\0", 6)))
                return fromTiff(segment.mid(6));
        }
        at += 2 + length;
    }
    return {};
}

QVExif QVExif::fromTiff(const QByteArray &tiff)
{
    QVExif exif;
    const TiffReader reader(tiff);
    if (!reader.valid)
        return exif;
    exif.found = true;

    const auto ifd0 = reader.ifd(reader.u32(4));
    if (ifd0.contains(0x0110))
        exif.camera = reader.ascii(ifd0.value(0x0110));

    // The Exif sub-IFD. Only these two IFDs are read, so a pointer loop cannot hang.
    QHash<quint16, TiffReader::Entry> sub;
    if (ifd0.contains(0x8769)) {
        const auto pointer = ifd0.value(0x8769);
        if (pointer.type == 4)
            sub = reader.ifd(reader.u32(pointer.valueOffset));
    }

    double value = 0;
    // libexif: "f/%.01f".
    if (sub.contains(0x829d) && reader.rational(sub.value(0x829d), &value))
        exif.aperture = format("f/%.01f", value);
    // libexif: "1/%.0f sec." below a second, else "%.0f sec.".
    if (sub.contains(0x829a) && reader.rational(sub.value(0x829a), &value) && value > 0) {
        exif.exposure = value < 1 ? format("1/%.0f sec.", 1.0 / value) : format("%.0f sec.", value);
    }
    quint16 number = 0;
    if (sub.contains(0x8827) && reader.shortValue(sub.value(0x8827), &number))
        exif.iso = QString::number(number);
    if (sub.contains(0x9207) && reader.shortValue(sub.value(0x9207), &number))
        exif.metering = meteringName(number);

    // eog: "%.1f (lens)", after "%.1f (35mm film), " when that is known.
    QString lens;
    QString film;
    if (sub.contains(0x920a) && reader.rational(sub.value(0x920a), &value))
        lens = format("%.1f (lens)", value);
    if (sub.contains(0xa405) && reader.shortValue(sub.value(0xa405), &number))
        film = format("%.1f (35mm film)", double(number));
    exif.focalLength = lens.isEmpty() ? film : film.isEmpty() ? lens : film + ", " + lens;

    if (sub.contains(0x9003)) {
        const QString text = reader.ascii(sub.value(0x9003));
        exif.taken = QDateTime::fromString(text, "yyyy:MM:dd HH:mm:ss");
    }
    return exif;
}
