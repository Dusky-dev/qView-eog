#ifndef QVSIDEPANE_H
#define QVSIDEPANE_H

#include <QFrame>

class QLabel;
class QPushButton;
class QToolButton;

// eog's side pane (eog-sidebar.c) with its one page, Properties (metadata-sidebar.ui,
// eog-metadata-sidebar.c): at the right of the image, a title with a close button, then the
// file's size, type, file size and folder, then the camera details, and Show Details.
class QVSidePane : public QFrame
{
    Q_OBJECT

public:
    explicit QVSidePane(QWidget *parent = nullptr);

    // Values for the shown file; an empty path clears them.
    struct Details
    {
        QString path;
        QSize size;
        qint64 fileSize = -1;
        QString aperture;
        QString exposure;
        QString focalLength;
        QString iso;
        QString metering;
        QString camera;
        QString date;
        QString time;
        bool hasMetadata = false;
    };
    void setDetails(const Details &details);

    // g_format_size and eog_util_create_width_height_string, as eog shows them.
    static QString formatFileSize(qint64 bytes);
    static QString formatImageSize(const QSize &size);

signals:
    void closeRequested();
    void showDetailsRequested();

private:
    QLabel *addRow(int row, const QString &name, bool gapAfter = false);

    QLabel *sizeLabel;
    QLabel *typeLabel;
    QLabel *fileSizeLabel;
    QLabel *folderLabel;
    QLabel *apertureLabel;
    QLabel *exposureLabel;
    QLabel *focalLengthLabel;
    QLabel *isoLabel;
    QLabel *meteringLabel;
    QLabel *cameraLabel;
    QLabel *dateLabel;
    QLabel *timeLabel;
    QPushButton *showDetailsButton;
    class QGridLayout *grid;
};

#endif // QVSIDEPANE_H
