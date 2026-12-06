#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "qvinfodialog.h"
#include "qvimagecore.h"
#include "qvgraphicsview.h"
#include "qvzoombar.h"
#include "qvoverlaybuttons.h"
#include "qvfullscreentoolbar.h"
#include "qvsidepane.h"
#include "openwith.h"

#include <QMainWindow>
#include <QShortcut>
#include <QNetworkAccessManager>
#include <QStack>

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    struct DeletedPaths
    {
        QString pathInTrash;
        QString previousPath;
    };

    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void requestPopulateOpenWithMenu();

    void populateOpenWithMenu(const QList<OpenWith::OpenWithItem> openWithItems);

    void refreshProperties();

    void updateWindowTitle();

    void updateWindowFilePath();

    void setWindowSize();

    bool getIsPixmapLoaded() const;

    void setJustLaunchedWithImage(bool value);

    // Shows and raises a hidden window when its view next reports a load (or a failed one).
    void showWhenLoaded();

    QScreen *screenContaining(const QRect &rect);

    void openRecent(int i);

    void openUrl(const QUrl &url);

    void pickUrl();

    void reloadFile();

    void openContainingFolder();

    void openWith(const OpenWith::OpenWithItem &exec);

    void showFileInfo();

    void askDeleteFile(bool permanent);

    void deleteFile(bool permanent);

    // The file on show was moved or removed by another program (for example a drag-out).
    void currentFileRemoved();

    void goToFileAfterRemoval();

    QString deleteFileLinuxFallback(const QString &path, bool putBack);

    void undoDelete();

    void copy();

    void paste();

    void rename();

    void zoomIn();

    void zoomOut();

    void zoomInToNextLevel();

    void actualSize();

    void zoomOutToPreviousLevel();

    void resetZoom();

    void toggleFit();

    void originalSize();

    void rotateRight();

    void rotateLeft();

    void mirror();

    void flip();

    void firstFile();

    void previousFile();

    void nextFile();

    void lastFile();

    void randomFile();

    void saveFrameAs();

    void pause();

    void nextFrame();

    void decreaseSpeed();

    void resetSpeed();

    void increaseSpeed();

    void toggleFullScreen();

    int getTitlebarOverlap() const;

    const QVImageCore::FileDetails &getCurrentFileDetails() const
    {
        return graphicsView->getCurrentFileDetails();
    }

public slots:
    void openFile(const QString &fileName);

    void toggleSlideshow();

    void toggleSidePane();

    void slideshowAction();

    void cancelSlideshow();

    void fileChanged();

    void disableActions();

    QVZoomBar *zoomBar() const { return zoomBarWidget; }

    // No menu for the toolbar area: it would offer to hide the bar, and with the menu bar
    // off by default nothing could bring it back.
    QMenu *createPopupMenu() override { return nullptr; }

protected:
    bool event(QEvent *event) override;

    void contextMenuEvent(QContextMenuEvent *event) override;

    void showEvent(QShowEvent *event) override;

    void closeEvent(QCloseEvent *event) override;

    void changeEvent(QEvent *event) override;

    void mousePressEvent(QMouseEvent *event) override;

    void mouseDoubleClickEvent(QMouseEvent *event) override;

    void paintEvent(QPaintEvent *event) override;

    void fullscreenChanged();

protected slots:
    void settingsUpdated();
    void shortcutsUpdated();

private:
    Ui::MainWindow *ui;
    QVGraphicsView *graphicsView;
    QVZoomBar *zoomBarWidget;
    QVOverlayButtons *overlayButtons;
    QVFullscreenToolbar *fullscreenToolbar;
    QVSidePane *sidePane;
    void applySidePane();
    void updateSidePane();

    QMenu *contextMenu;
    QMenu *virtualMenu;

    QTimer *slideshowTimer;

    QShortcut *escShortcut;

    QVInfoDialog *info;

    QColor customBackgroundColor;

    bool justLaunchedWithImage;

    bool shownOnce = false;
    bool welcomeOnFirstShow = false;
    QMetaObject::Connection showWhenLoadedConnection;

    Qt::WindowStates storedWindowState;

    QNetworkAccessManager networkAccessManager;

    QStack<DeletedPaths> lastDeletedFiles;

    QTimer *populateOpenWithTimer;
    QFutureWatcher<QList<OpenWith::OpenWithItem>> openWithFutureWatcher;
};

#endif // MAINWINDOW_H
