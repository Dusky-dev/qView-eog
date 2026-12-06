#ifndef QVEXIF_H
#define QVEXIF_H

#include <QByteArray>
#include <QDateTime>
#include <QString>

// The few EXIF values eog's Properties pane shows, read from a JPEG's APP1 segment and
// formatted as libexif's exif_entry_get_value does (checked against the exif tool), with
// eog's own focal length text (eog_exif_util_set_focal_length_label_text).
struct QVExif
{
    bool found = false; // the file has EXIF data (eog then offers Show Details)
    QString aperture;
    QString exposure;
    QString focalLength;
    QString iso;
    QString metering;
    QString camera;
    QDateTime taken; // DateTimeOriginal, if valid

    // Reads the start of the file only; any malformed data gives what was read before it.
    static QVExif fromFile(const QString &path);
    static QVExif fromJpeg(const QByteArray &data);
    static QVExif fromTiff(const QByteArray &tiff);
};

#endif // QVEXIF_H
