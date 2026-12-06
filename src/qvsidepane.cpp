#include "qvsidepane.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeDatabase>
#include <QPushButton>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

QVSidePane::QVSidePane(QWidget *parent) : QFrame(parent)
{
    setObjectName("sidePane");
    // Its own background: the window paints the image's background behind the view.
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::Window);
    setFrameShape(QFrame::NoFrame);
    // eog_window_construct_ui: gtk_widget_set_size_request (priv->sidebar, 210, -1).
    setFixedWidth(210);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // eog_sidebar_init: the page title, and a close button ("Hide sidebar").
    auto *header = new QHBoxLayout();
    header->setContentsMargins(6, 3, 3, 3);
    auto *title = new QLabel(tr("Properties"));
    title->setObjectName("sidePaneTitle");
    header->addWidget(title, 1);
    auto *close = new QToolButton();
    close->setObjectName("sidePaneClose");
    close->setAutoRaise(true);
    close->setFocusPolicy(Qt::NoFocus);
    close->setToolTip(tr("Hide sidebar"));
    const QIcon closeIcon =
            QIcon::fromTheme("window-close-symbolic", QIcon::fromTheme("window-close"));
    if (closeIcon.isNull())
        close->setText(QString::fromUtf8("✕"));
    else
        close->setIcon(closeIcon);
    connect(close, &QToolButton::clicked, this, &QVSidePane::closeRequested);
    header->addWidget(close);
    outer->addLayout(header);

    // metadata-sidebar.ui: 6 px margins at the sides and bottom, rows 3 px apart, 6 px between
    // the columns, 12 px after Folder and after Camera.
    auto *body = new QVBoxLayout();
    body->setContentsMargins(6, 6, 6, 6);
    body->setSpacing(12);
    grid = new QGridLayout();
    grid->setVerticalSpacing(3);
    grid->setHorizontalSpacing(6);
    grid->setColumnStretch(1, 1);
    sizeLabel = addRow(0, tr("Size"));
    typeLabel = addRow(1, tr("Type"));
    fileSizeLabel = addRow(2, tr("File Size"));
    folderLabel = addRow(3, tr("Folder"), true);
    apertureLabel = addRow(4, tr("Aperture"));
    exposureLabel = addRow(5, tr("Exposure"));
    focalLengthLabel = addRow(6, tr("Focal Length"));
    isoLabel = addRow(7, tr("ISO"));
    meteringLabel = addRow(8, tr("Metering"));
    cameraLabel = addRow(9, tr("Camera"), true);
    dateLabel = addRow(10, tr("Date"));
    timeLabel = addRow(11, tr("Time"));
    body->addLayout(grid);

    // The folder is a link that opens it, as eog's (no visited colour).
    folderLabel->setTextFormat(Qt::RichText);
    folderLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
    folderLabel->setOpenExternalLinks(false);
    connect(folderLabel, &QLabel::linkActivated, this,
            [](const QString &link) { QDesktopServices::openUrl(QUrl(link)); });

    showDetailsButton = new QPushButton(tr("Show Details"));
    showDetailsButton->setObjectName("sidePaneShowDetails");
    connect(showDetailsButton, &QPushButton::clicked, this, &QVSidePane::showDetailsRequested);
    body->addWidget(showDetailsButton, 0, Qt::AlignHCenter);
    body->addStretch();
    outer->addLayout(body, 1);

    setDetails({});
}

QLabel *QVSidePane::addRow(int row, const QString &name, bool gapAfter)
{
    // The names are dimmed and right-aligned, the values left-aligned, wrapped and selectable.
    auto *nameLabel = new QLabel(name);
    nameLabel->setAlignment(Qt::AlignRight | Qt::AlignTop);
    QPalette dim = nameLabel->palette();
    QColor dimColor = dim.color(QPalette::WindowText);
    dimColor.setAlphaF(0.55); // Adwaita's dim-label opacity
    dim.setColor(QPalette::WindowText, dimColor);
    nameLabel->setPalette(dim);
    auto *value = new QLabel();
    value->setObjectName("sidePaneValue" + QString::number(row));
    value->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    value->setWordWrap(true);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    if (gapAfter) {
        nameLabel->setContentsMargins(0, 0, 0, 12);
        value->setContentsMargins(0, 0, 0, 12);
    }
    grid->addWidget(nameLabel, row, 0);
    grid->addWidget(value, row, 1);
    return value;
}

void QVSidePane::setDetails(const Details &details)
{
    if (details.path.isEmpty()) {
        for (QLabel *label :
             { sizeLabel, typeLabel, fileSizeLabel, folderLabel, apertureLabel, exposureLabel,
               focalLengthLabel, isoLabel, meteringLabel, cameraLabel, dateLabel, timeLabel })
            label->clear();
        showDetailsButton->hide();
        return;
    }

    const QFileInfo info(details.path);
    sizeLabel->setText(formatImageSize(details.size));
    // g_content_type_get_description
    const QString type = QMimeDatabase().mimeTypeForFile(info).comment();
    typeLabel->setText(type.isEmpty() ? tr("Unknown") : type);
    fileSizeLabel->setText(formatFileSize(details.fileSize));
    const QDir folder = info.dir();
    const QString folderName = folder.isRoot() ? folder.absolutePath() : folder.dirName();
    folderLabel->setText(
            QString("<a href=\"%1\">%2</a>")
                    .arg(QUrl::fromLocalFile(folder.absolutePath()).toString().toHtmlEscaped(),
                         folderName.toHtmlEscaped()));
    folderLabel->setToolTip(folder.absolutePath());

    apertureLabel->setText(details.aperture);
    exposureLabel->setText(details.exposure);
    focalLengthLabel->setText(details.focalLength);
    isoLabel->setText(details.iso);
    meteringLabel->setText(details.metering);
    cameraLabel->setText(details.camera);
    dateLabel->setText(details.date);
    timeLabel->setText(details.time);
    // eog shows the button only for images with metadata.
    showDetailsButton->setVisible(details.hasMetadata);
}

QString QVSidePane::formatFileSize(qint64 bytes)
{
    // g_format_size: SI units, "%u bytes" below 1 kB, then one decimal.
    if (bytes < 0)
        return QString();
    if (bytes < 1000)
        return bytes == 1 ? tr("1 byte") : tr("%1 bytes").arg(bytes);
    const char *units[] = { "kB", "MB", "GB", "TB", "PB" };
    double value = bytes / 1000.0;
    int unit = 0;
    while (value >= 1000.0 && unit < 4) {
        value /= 1000.0;
        ++unit;
    }
    return QString("%1 %2").arg(QLocale().toString(value, 'f', 1), units[unit]);
}

QString QVSidePane::formatImageSize(const QSize &size)
{
    // eog_util_create_width_height_string: "%i × %i pixels" (plural by width * height).
    if (!size.isValid())
        return QString();
    return (qint64(size.width()) * size.height() == 1 ? tr("%1 × %2 pixel") : tr("%1 × %2 pixels"))
            .arg(size.width())
            .arg(size.height());
}
