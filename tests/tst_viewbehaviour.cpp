// Behaviour of the image view that is meant to match Eye of GNOME.
#include <QtTest>
#include <QGraphicsPixmapItem>
#include <QImage>
#include <QBuffer>
#include <QSaveFile>
#include <QMimeDatabase>
#include <QScrollBar>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QWheelEvent>

#include "qvapplication.h"
#include "qvgraphicsview.h"
#include "mainwindow.h"
#include <QDrag>
#include <QSettings>
#include <QScreen>
#include "settingsmanager.h"
#include "zoommath.h"
#include "qvzoombar.h"
#include "qvinfodialog.h"
#include "qvwelcomedialog.h"
#include "qvoptionsdialog.h"
#include "qvexif.h"
#include "qvsidepane.h"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include "qvwindowframe.h"
#include "qvwindowplatform.h"
#include "qvdecorationhost.h"
#include "qvkdelook.h"
#include "actionmanager.h"
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QToolButton>
#include <QToolTip>
#include <QTimer>

// Sorts first: the Open With menus show only 10 apps.
static const QString fakeViewerName = QStringLiteral("0 qeog test viewer");

class ViewBehaviourTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void largeImageFitsWithBorder();
    void smallImageShownAtActualSize();
    void zoomClampsAtTwentyTimes();
    void zoomClampsAtTwoPercent();
    void wheelStepIsFivePercent();
    void wheelKeepsPointUnderCursor();
    void smallImageStaysCentred();
    void fittedImageRefitsOnResize();
    void zoomedImageKeepsZoomOnResize();
    void movableOnlyWhenLargerThanView();
    void leftDragPansZoomedImage();
    void preferredLevelJumps();
    void shiftWheelScrollsSideways();
    void ctrlWheelScrollsVertically();
    void eogZoomShortcuts();
    void dragOutStartsWithUrlOnly();
    void noDragOutWhenMovable();
    void mainWindowFirstDisplay();
    void fittedImageIsNeverMovable();
    void panningNeverLeavesGap();
    void middleButtonIgnoredWhenNotMovable();
    void wheelScrollModeLeftDragDragsOut();
    void mainWindowDoubleClickAndMiddleButton();
    void migratesOnlyUpstreamDefaults();
    void noDuplicateDefaultShortcuts();
    void rotatedImageStaysFitted();
    void mirroredAndFlippedZoomKeepsAnchor();
    void animatedGifFitsAndZooms();
    void svgFitsAndZooms();
    void fullscreenEnlargesSmallImage();
    void toggleFitLeavesZoomAlone();
    void mainWindowEogKeys();
    void f11TogglesFullscreen();
    void dragOutMoveShowsNextFile();
    void folderWatchFollowsDisk();
    void folderWatchKeepsQViewOwnChanges();
    void folderWatchLastFileAndFolderRemoved();
    void folderWatchLastInListShowsNewLast();
    void zoomSignalFollowsEveryPath();
    void zoomSignalOnLoadAndClose();
    void zoomBarControls();
    void zoomBarWithoutImage();
    void zoomBarLimitsLikeEog();
    void mainWindowZoomBar();
    void mainWindowZoomBarKeys();
    void zoomBarWindowControls();
    void zoomBarKwinButtonLayout();
    void kdeConfigCascade();
    void kdeTitleBarColors();
    void zoomBarKdeLook();
    void windowFrameEdges();
    void windowFrameLayout();
    void windowFrameStates();
    void windowFrameSetting();
    void windowShadowSource();
    void windowRoundedCorners();
    void newWindowFirstShowSize_data();
    void newWindowFirstShowSize();
    void newWindowShowsAfterFailedLoad_data();
    void newWindowShowsAfterFailedLoad();
    void newWindowWelcomeDialog();
    void overlayButtonsLikeEog();
    void overlayButtonsFade();
    void overlayButtonsWithoutImage();
    void overlayButtonsOneImage();
    void smoothingFollowsZoomDirection();
    void automaticOrientation();
    void slideshowLoopSequence();
    void transparentPartsLikeEog();
    void preferencesLikeEog();
    void reloadsWhenFileChangesOnDisk();
    void fullscreenToolbarLikeEog();
    void sidePaneLikeEog();
    void sidePaneExifLikeEog();
    void contextMenuLikeEog();
    void zoomBarHostedDecoration();

private:
    bool load(const QString &path);
    void wheel(const QPoint &pos, int delta, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    QRectF imageRectInViewport() const;

    QTemporaryDir dir;
    QString largePath;
    QString smallPath;
    QVGraphicsView *view = nullptr;
};

void ViewBehaviourTests::initTestCase()
{
    QVERIFY(dir.isValid());
    // No welcome dialog over the test windows (it takes their input); newWindowWelcomeDialog
    // clears this itself.
    QSettings().setValue("firstlaunch", true);
    largePath = dir.filePath("large.png");
    smallPath = dir.filePath("small.png");

    QImage large(4000, 3000, QImage::Format_RGB32);
    large.fill(Qt::darkCyan);
    QVERIFY(large.save(largePath));
    QImage small(200, 100, QImage::Format_RGB32);
    small.fill(Qt::darkRed);
    QVERIFY(small.save(smallPath));
}

void ViewBehaviourTests::init()
{
    view = new QVGraphicsView();
    view->resize(1000, 800);
    view->show();
    QVERIFY(QTest::qWaitForWindowExposed(view));
}

void ViewBehaviourTests::cleanup()
{
    delete view;
    view = nullptr;
}

bool ViewBehaviourTests::load(const QString &path)
{
    QSignalSpy spy(view, &QVGraphicsView::fileChanged);
    view->loadFile(path);
    return !spy.isEmpty() || spy.wait(10000);
}

void ViewBehaviourTests::wheel(const QPoint &pos, int delta, Qt::KeyboardModifiers modifiers)
{
    QWheelEvent event(QPointF(pos), QPointF(view->viewport()->mapToGlobal(pos)), QPoint(),
                      QPoint(0, delta), Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
    QApplication::sendEvent(view->viewport(), &event);
}

QRectF ViewBehaviourTests::imageRectInViewport() const
{
    const QSize imageSize = view->getCurrentFileDetails().loadedPixmapSize;
    const qreal zoom = view->getZoomLevel();
    // The view's item may hold a rescaled pixmap; compute from the scene instead.
    const auto items = view->scene()->items();
    for (const QGraphicsItem *item : items) {
        if (const auto *pixmapItem = dynamic_cast<const QGraphicsPixmapItem *>(item))
            return view->viewportTransform().mapRect(pixmapItem->sceneBoundingRect());
    }
    return QRectF(QPointF(), QSizeF(imageSize) * zoom);
}

void ViewBehaviourTests::largeImageFitsWithBorder()
{
    QVERIFY(load(largePath));
    QVERIFY(view->isFitted());
    // Like eog's fit: no margin, so the limiting side (width) touches both edges...
    QVERIFY(qFuzzyCompare(view->getZoomLevel(),
                          QVZoom::fitMargin * view->viewport()->width() / 4000.0));
    const QRectF rect = imageRectInViewport();
    QVERIFY2(qAbs(rect.left()) <= 1.0 && qAbs(view->viewport()->width() - rect.right()) <= 1.0,
             qPrintable(QString("left %1 right %2").arg(rect.left()).arg(rect.right())));
    // ...and the other axis is centred.
    QVERIFY(qAbs(rect.center().y() - QRectF(view->viewport()->rect()).center().y()) <= 1.0);
    // ...and it is not pannable, so a left drag drags the file out.
    QVERIFY(!view->isImageMovable());
    // Zooming in fills the window edge to edge.
    view->zoomIn();
    view->zoomIn();
    const QRectF zoomed = imageRectInViewport();
    QVERIFY(zoomed.left() <= 0.5 && zoomed.right() >= view->viewport()->width() - 0.5);
}

void ViewBehaviourTests::smallImageShownAtActualSize()
{
    QVERIFY(load(smallPath));
    QCOMPARE(view->getZoomLevel(), 1.0);
    const QRectF rect = imageRectInViewport();
    QVERIFY(qAbs(rect.width() - 200) <= 1.0);
    const QPointF offCentre = rect.center() - QRectF(view->viewport()->rect()).center();
    QVERIFY(qAbs(offCentre.x()) <= 1.0 && qAbs(offCentre.y()) <= 1.0);
}

void ViewBehaviourTests::zoomClampsAtTwentyTimes()
{
    QVERIFY(load(largePath));
    for (int i = 0; i < 200; i++)
        view->zoomIn();
    QCOMPARE(view->getZoomLevel(), QVZoom::maxZoom);
    QVERIFY(!view->isFitted());
}

void ViewBehaviourTests::zoomClampsAtTwoPercent()
{
    QVERIFY(load(largePath));
    for (int i = 0; i < 400; i++)
        view->zoomOut();
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), QVZoom::minZoom));
}

void ViewBehaviourTests::wheelStepIsFivePercent()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1.0));
    wheel(view->viewport()->rect().center(), 120);
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1.05));
    wheel(view->viewport()->rect().center(), -120);
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1.0));
}

void ViewBehaviourTests::wheelKeepsPointUnderCursor()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    const QPoint cursor(300, 250);
    const QPointF before = view->mapToScene(cursor);
    for (int i = 0; i < 10; i++)
        wheel(cursor, 120);
    // The same scene point is still under the cursor, within rounding.
    const QPointF drift = view->viewportTransform().map(before) - QPointF(cursor);
    QVERIFY2(qAbs(drift.x()) < 2.0 && qAbs(drift.y()) < 2.0,
             qPrintable(QString("drifted %1,%2").arg(drift.x()).arg(drift.y())));
}

void ViewBehaviourTests::smallImageStaysCentred()
{
    QVERIFY(load(smallPath));
    const QPoint corner(10, 10);
    // Zoom out from a corner: once the image is smaller than the view it is centred, whatever
    // the cursor position, and stays centred on the way back in.
    for (int i = 0; i < 40; i++)
        wheel(corner, -120);
    for (int i = 0; i < 3; i++)
        wheel(corner, 120);
    const QRectF rect = imageRectInViewport();
    QVERIFY(rect.width() < view->viewport()->width());
    const QPointF offCentre = rect.center() - QRectF(view->viewport()->rect()).center();
    QVERIFY2(qAbs(offCentre.x()) <= 1.0 && qAbs(offCentre.y()) <= 1.0,
             qPrintable(QString("off centre by %1,%2").arg(offCentre.x()).arg(offCentre.y())));
}

void ViewBehaviourTests::fittedImageRefitsOnResize()
{
    QVERIFY(load(largePath));
    QVERIFY(view->isFitted());
    const qreal before = view->getZoomLevel();
    view->resize(500, 400);
    QTest::qWait(50);
    QVERIFY(view->isFitted());
    QVERIFY(view->getZoomLevel() < before * 0.6);
}

void ViewBehaviourTests::zoomedImageKeepsZoomOnResize()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    view->resize(500, 400);
    QTest::qWait(50);
    QVERIFY(!view->isFitted());
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1.0));
    // No gap at the edges: a 4000 px wide image at 100% covers the view.
    const QRectF rect = imageRectInViewport();
    QVERIFY(rect.left() <= 0.5 && rect.right() >= view->viewport()->width() - 0.5);
}

void ViewBehaviourTests::movableOnlyWhenLargerThanView()
{
    QVERIFY(load(largePath));
    QVERIFY(!view->isImageMovable());
    view->setZoomLevel(1.0);
    QVERIFY(view->isImageMovable());
    QVERIFY(load(smallPath));
    QVERIFY(!view->isImageMovable());
}

void ViewBehaviourTests::leftDragPansZoomedImage()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    const int before = view->horizontalScrollBar()->value();
    QWidget *viewport = view->viewport();
    QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(500, 400));
    QMouseEvent move(QEvent::MouseMove, QPointF(400, 400),
                     QPointF(viewport->mapToGlobal(QPoint(400, 400))), Qt::NoButton, Qt::LeftButton,
                     Qt::NoModifier);
    QApplication::sendEvent(viewport, &move);
    QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(400, 400));
    QCOMPARE(view->horizontalScrollBar()->value(), before + 100);
}

void ViewBehaviourTests::preferredLevelJumps()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(0.9);
    view->zoomInToNextLevel();
    QCOMPARE(view->getZoomLevel(), 1.0);
    view->zoomInToNextLevel();
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1 / 0.75));
    view->zoomOutToPreviousLevel();
    view->zoomOutToPreviousLevel();
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1 / 1.5));
}

void ViewBehaviourTests::shiftWheelScrollsSideways()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    const qreal zoom = view->getZoomLevel();
    const int x = view->horizontalScrollBar()->value();
    const int y = view->verticalScrollBar()->value();
    wheel(QPoint(500, 400), -120, Qt::ShiftModifier);
    QCOMPARE(view->getZoomLevel(), zoom);
    QVERIFY(view->horizontalScrollBar()->value() != x);
    QCOMPARE(view->verticalScrollBar()->value(), y);
}

void ViewBehaviourTests::ctrlWheelScrollsVertically()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    const qreal zoom = view->getZoomLevel();
    const int x = view->horizontalScrollBar()->value();
    const int y = view->verticalScrollBar()->value();
    wheel(QPoint(500, 400), -120, Qt::ControlModifier);
    QCOMPARE(view->getZoomLevel(), zoom);
    QCOMPARE(view->horizontalScrollBar()->value(), x);
    QVERIFY(view->verticalScrollBar()->value() != y);
}

void ViewBehaviourTests::eogZoomShortcuts()
{
    auto &actions = qvApp->getActionManager();
    const auto has = [&actions](const QString &key, const QKeySequence &sequence) {
        return actions.getAction(key)->shortcuts().contains(sequence);
    };
    QVERIFY(has("zoomin", QKeySequence(Qt::Key_Equal)));
    QVERIFY(has("zoomin", QKeySequence(Qt::Key_Plus)));
    QVERIFY(has("zoomout", QKeySequence(Qt::Key_Minus)));
    QVERIFY(has("zoominlevel", QKeySequence(Qt::CTRL | Qt::Key_Equal)));
    QVERIFY(has("zoomoutlevel", QKeySequence(Qt::CTRL | Qt::Key_Minus)));
}

// Press and move past the drag distance; report whether a drag started and with what data.
// Only on the offscreen platform, where QDrag::exec returns at once: the QDrag object is then
// still alive (deleted later) straight after the move event.
static bool dragFrom(QWidget *viewport, QStringList *urls, bool *hasImage,
                     Qt::DropActions *actions = nullptr, Qt::DropAction *defaultAction = nullptr)
{
    QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(500, 400));
    const QPoint far(500 + 3 * QApplication::startDragDistance(), 400);
    QMouseEvent move(QEvent::MouseMove, QPointF(far), QPointF(viewport->mapToGlobal(far)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &move);

    const auto drags = viewport->parentWidget()->findChildren<QDrag *>();
    bool started = false;
    if (!drags.isEmpty() && drags.last()->mimeData()) {
        started = true;
        const QMimeData *mime = drags.last()->mimeData();
        for (const QUrl &url : mime->urls())
            *urls << url.toLocalFile();
        *hasImage = mime->hasImage();
        if (actions)
            *actions = drags.last()->supportedActions();
        if (defaultAction)
            *defaultAction = drags.last()->defaultAction();
    }
    QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, far);
    return started;
}

void ViewBehaviourTests::dragOutStartsWithUrlOnly()
{
    if (QGuiApplication::platformName() != "offscreen")
        QSKIP("A drag needs a real pointer except on the offscreen platform");
    QVERIFY(load(largePath));
    QVERIFY(!view->isImageMovable());
    QStringList urls;
    bool hasImage = true;
    Qt::DropActions actions;
    Qt::DropAction defaultAction = Qt::IgnoreAction;
    QVERIFY(dragFrom(view->viewport(), &urls, &hasImage, &actions, &defaultAction));
    QCOMPARE(urls, QStringList{ QFileInfo(largePath).absoluteFilePath() });
    QVERIFY(!hasImage);
    // Like eog: copy, move or link, copy by default.
    QCOMPARE(actions, Qt::CopyAction | Qt::MoveAction | Qt::LinkAction);
    QCOMPARE(defaultAction, Qt::CopyAction);
    // The view did not pan or reload.
    QVERIFY(view->isFitted());
}

void ViewBehaviourTests::noDragOutWhenMovable()
{
    if (QGuiApplication::platformName() != "offscreen")
        QSKIP("A drag needs a real pointer except on the offscreen platform");
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    QStringList urls;
    bool hasImage = false;
    QVERIFY(!dragFrom(view->viewport(), &urls, &hasImage));
}

void ViewBehaviourTests::mainWindowFirstDisplay()
{
    // Through the real launch path (window sized to the first image), as eog 50.4 measured on
    // KDE Plasma: an image that fits on screen opens at 100% in a view 52 x 54 px larger than
    // the image, so it has a 26 px border left and right and 27 px top and bottom; a larger
    // image is scaled to fit the window.
    QString mediumPath = dir.filePath("medium.png");
    QImage medium(600, 400, QImage::Format_RGB32);
    medium.fill(Qt::white);
    QVERIFY(medium.save(mediumPath));

    for (const QString &path : { mediumPath, largePath }) {
        MainWindow window;
        window.setJustLaunchedWithImage(true);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *windowView = window.findChild<QVGraphicsView *>();
        QVERIFY(windowView);
        QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
        window.openFile(path);
        QVERIFY(!spy.isEmpty() || spy.wait(10000));
        QTest::qWait(300);

        const QString shot =
                QDir(qEnvironmentVariable("QV_TEST_SCREENSHOT_DIR", QDir::tempPath()))
                        .filePath("first_display_" + QFileInfo(path).baseName() + ".png");
        window.grab().save(shot);
        qInfo().noquote() << "screenshot" << shot << "zoom" << windowView->getZoomLevel()
                          << "viewport" << windowView->viewport()->size() << "screen"
                          << window.screen()->size();

        QVERIFY(windowView->isFitted());
        QVERIFY(!windowView->isImageMovable());
        const QRectF rect =
                windowView->viewportTransform().mapRect(windowView->scene()->itemsBoundingRect());
        const QRectF viewport = windowView->viewport()->rect();
        QVERIFY(qAbs(rect.center().x() - viewport.center().x()) <= 1.0);
        QVERIFY(qAbs(rect.center().y() - viewport.center().y()) <= 1.0);
        const QSize screen = window.screen()->size();
        const bool fitsOnScreen = 652 <= screen.width() * 0.85 && 454 <= screen.height() * 0.85;
        if (path == mediumPath && fitsOnScreen) {
            QCOMPARE(windowView->getZoomLevel(), 1.0);
            QCOMPARE(windowView->viewport()->size(), QSize(652, 454));
            QVERIFY(qAbs(rect.left() - 26) <= 0.5 && qAbs(rect.top() - 27) <= 0.5);
        } else if (path == largePath) {
            // Within 85% of the screen, touching the view on its limiting side.
            // (eog's 360x350 minimum wins on a very small screen, as in eog.)
            QVERIFY(window.width() <= qMax(screen.width() * 0.85, 360.0) + 1
                    && window.height() <= qMax(screen.height() * 0.85, 350.0) + 1);
            QVERIFY(qAbs(rect.width() - viewport.width()) <= 1.0
                    || qAbs(rect.height() - viewport.height()) <= 1.0);
        }
        window.close();
    }
}

void ViewBehaviourTests::fittedImageIsNeverMovable()
{
    // With no fit margin the image touches the view on one axis: rounding there must not
    // make it pannable, at odd sizes and after the delayed smooth rescale.
    const QList<QSize> viewSizes = { { 1001, 777 }, { 999, 601 }, { 641, 479 }, { 333, 1001 } };
    for (const QString &path : { largePath, smallPath }) {
        QVERIFY(load(path));
        for (const QSize &size : viewSizes) {
            view->resize(size);
            QTest::qWait(120);
            QVERIFY(view->isFitted());
            QVERIFY2(!view->isImageMovable(),
                     qPrintable(QString("%1 movable at %2x%3")
                                        .arg(QFileInfo(path).fileName())
                                        .arg(size.width())
                                        .arg(size.height())));
        }
    }
}

void ViewBehaviourTests::mainWindowDoubleClickAndMiddleButton()
{
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    // With no image the title is the program's name.
    QCOMPARE(window.windowTitle(), QString("qtEoG"));
    auto *windowView = window.findChild<QVGraphicsView *>();
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(largePath);
    QVERIFY(!spy.isEmpty() || spy.wait(10000));

    // Middle button pans like eog (it no longer resets the zoom).
    windowView->setZoomLevel(1.0);
    const int before = windowView->horizontalScrollBar()->value();
    QTest::mousePress(windowView->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(300, 200));
    QMouseEvent move(QEvent::MouseMove, QPointF(250, 200),
                     QPointF(windowView->viewport()->mapToGlobal(QPoint(250, 200))), Qt::NoButton,
                     Qt::MiddleButton, Qt::NoModifier);
    QApplication::sendEvent(windowView->viewport(), &move);
    QTest::mouseRelease(windowView->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(250, 200));
    QCOMPARE(windowView->horizontalScrollBar()->value(), before + 50);
    QVERIFY(!windowView->isFitted());
    QCOMPARE(windowView->getZoomLevel(), 1.0);
    windowView->resetScale();

    // Double-click on a fitted (not movable) image still toggles fullscreen.
    QVERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QTest::mouseDClick(windowView->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
    QTRY_VERIFY(window.windowState().testFlag(Qt::WindowFullScreen));
    // And back; this also stops the saved window state affecting later tests.
    QTest::mouseDClick(windowView->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
    QTRY_VERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    window.close();
}

void ViewBehaviourTests::migratesOnlyUpstreamDefaults()
{
    {
        QSettings settings;
        settings.remove("eogmigration");
        settings.setValue("options/scalefactor", 25);
        settings.setValue("options/pastactualsizeenabled", true);
        settings.setValue("options/cursorzoom", true);
        QStringList oldZoomIn;
        for (const auto &sequence : QKeySequence::keyBindings(QKeySequence::ZoomIn))
            oldZoomIn << sequence.toString();
        if (!oldZoomIn.contains(QKeySequence(Qt::CTRL | Qt::Key_Equal).toString()))
            oldZoomIn << QKeySequence(Qt::CTRL | Qt::Key_Equal).toString();
        settings.setValue("shortcuts/zoomin", oldZoomIn);
        settings.setValue("shortcuts/zoomout", QStringList{ "Z" }); // a user's own choice
        settings.setValue("shortcuts/mirror", QStringList{ "F" });
        settings.setValue("shortcuts/resetzoom", QStringList{ "Ctrl+0" });
    }
    SettingsManager::migrateFromUpstreamDefaults();
    {
        QSettings settings;
        QVERIFY(!settings.contains("options/scalefactor"));
        QVERIFY(!settings.contains("options/pastactualsizeenabled"));
        QVERIFY(settings.contains("options/cursorzoom"));
        QVERIFY(!settings.contains("shortcuts/zoomin"));
        QCOMPARE(settings.value("shortcuts/zoomout").toStringList(), QStringList{ "Z" });
        QVERIFY(!settings.contains("shortcuts/mirror"));
        QVERIFY(!settings.contains("shortcuts/resetzoom"));
        QCOMPARE(settings.value("eogmigration").toInt(), 3);

        // Runs once: a value set afterwards is left alone.
        settings.setValue("options/scalefactor", 25);
    }
    SettingsManager::migrateFromUpstreamDefaults();
    QCOMPARE(QSettings().value("options/scalefactor").toInt(), 25);

    // A file migrated by an earlier build (step 1) still gets the later step, and step 1 is not
    // run again.
    {
        QSettings settings;
        settings.setValue("eogmigration", 1);
        settings.setValue("shortcuts/mirror", QStringList{ "F" });
        settings.setValue("shortcuts/resetzoom", QStringList{ "R" }); // a user's own choice
        settings.setValue("shortcuts/actualsize", QStringList{ "1" }); // the earlier default
    }
    SettingsManager::migrateFromUpstreamDefaults();
    {
        QSettings settings;
        QVERIFY(!settings.contains("shortcuts/mirror"));
        QCOMPARE(settings.value("shortcuts/resetzoom").toStringList(), QStringList{ "R" });
        QVERIFY(!settings.contains("shortcuts/actualsize"));
        QCOMPARE(settings.value("options/scalefactor").toInt(), 25);
        QCOMPARE(settings.value("eogmigration").toInt(), 3);
    }
    // Step 3: the old default background is dropped (eog's black is the default now); a colour
    // the user chose is kept. A file at step 2 gets only step 3.
    {
        QSettings settings;
        settings.setValue("eogmigration", 2);
        settings.setValue("options/bgcolor", "#212121");
        settings.setValue("shortcuts/mirror", QStringList{ "F" }); // a choice made after step 2
    }
    SettingsManager::migrateFromUpstreamDefaults();
    {
        QSettings settings;
        QVERIFY(!settings.contains("options/bgcolor"));
        QCOMPARE(settings.value("shortcuts/mirror").toStringList(), QStringList{ "F" });
        QCOMPARE(settings.value("eogmigration").toInt(), 3);
        settings.setValue("eogmigration", 2);
        settings.setValue("options/bgcolor", "#336699");
    }
    SettingsManager::migrateFromUpstreamDefaults();
    QCOMPARE(QSettings().value("options/bgcolor").toString(), QString("#336699"));
    QSettings().remove("options/bgcolor");
    QSettings().remove("shortcuts/mirror");
    QSettings().remove("options/scalefactor");
    QSettings().remove("shortcuts/zoomout");
    QSettings().remove("shortcuts/resetzoom");
    QSettings().remove("options/cursorzoom");
}

void ViewBehaviourTests::noDuplicateDefaultShortcuts()
{
    // Qt fires neither action when two share a key, so a clash would silently break both.
    QHash<QString, QString> owner;
    for (const auto &shortcut : qvApp->getShortcutManager().getShortcutsList()) {
        for (const QString &key : shortcut.defaultShortcuts) {
            QVERIFY2(!owner.contains(key),
                     qPrintable(QString("%1 is bound to both %2 and %3")
                                        .arg(key, owner.value(key), shortcut.name)));
            owner.insert(key, shortcut.name);
        }
    }
    auto &actions = qvApp->getActionManager();
    QVERIFY(actions.getAction("actualsize")->shortcuts().contains(QKeySequence(Qt::Key_1)));
    QVERIFY(actions.getAction("actualsize")
                    ->shortcuts()
                    .contains(QKeySequence(Qt::CTRL | Qt::Key_0)));
    QVERIFY(actions.getAction("togglefit")->shortcuts().contains(QKeySequence(Qt::Key_F)));
    QVERIFY(actions.getAction("mirror")->shortcuts().isEmpty());
    QVERIFY(actions.getAction("resetzoom")->shortcuts().isEmpty());
}

// Fitted, inside the viewport with a border, and centred.
static void verifyFittedAndCentred(QVGraphicsView *view)
{
    QVERIFY(view->isFitted());
    const QRectF rect = view->viewportTransform().mapRect(view->scene()->itemsBoundingRect());
    const QRectF viewport = view->viewport()->rect();
    // Inside the view (it may touch the edges on its limiting side: eog's fit has no margin).
    QVERIFY2(rect.left() >= -0.5 && rect.top() >= -0.5 && rect.right() <= viewport.right() + 1.5
                     && rect.bottom() <= viewport.bottom() + 1.5,
             qPrintable(QString("image %1,%2 %3x%4")
                                .arg(rect.left())
                                .arg(rect.top())
                                .arg(rect.width())
                                .arg(rect.height())));
    QVERIFY(qAbs(rect.center().x() - viewport.center().x()) <= 1.0);
    QVERIFY(qAbs(rect.center().y() - viewport.center().y()) <= 1.0);
}

void ViewBehaviourTests::rotatedImageStaysFitted()
{
    QVERIFY(load(largePath));
    const qreal before = view->getZoomLevel();
    view->rotateImage(90);
    QTest::qWait(100);
    QCOMPARE(view->getCurrentFileDetails().loadedPixmapSize, QSize(3000, 4000));
    verifyFittedAndCentred(view);
    // Now height limits: 95% of 800 / 4000.
    QVERIFY(qFuzzyCompare(view->getZoomLevel(),
                          QVZoom::fitMargin * view->viewport()->height() / 4000.0));
    QVERIFY(view->getZoomLevel() < before);
}

void ViewBehaviourTests::mirroredAndFlippedZoomKeepsAnchor()
{
    QVERIFY(load(largePath));
    // Mirror and flip, then refit, as MainWindow::mirror and flip do.
    view->scale(-1, 1);
    view->scale(1, -1);
    view->resetScale();
    view->setZoomLevel(1.0);
    QVERIFY(view->transform().m11() < 0 && view->transform().m22() < 0);
    const QPoint cursor(300, 250);
    const QPointF before = view->mapToScene(cursor);
    for (int i = 0; i < 10; i++)
        wheel(cursor, 120);
    const QPointF drift = view->viewportTransform().map(before) - QPointF(cursor);
    QVERIFY2(qAbs(drift.x()) < 2.0 && qAbs(drift.y()) < 2.0,
             qPrintable(QString("drifted %1,%2").arg(drift.x()).arg(drift.y())));
    // Still mirrored and flipped after the smooth rescale runs.
    QTest::qWait(150);
    QVERIFY(view->transform().m11() < 0 && view->transform().m22() < 0);
}

void ViewBehaviourTests::animatedGifFitsAndZooms()
{
    QVERIFY(load(QString(QV_TEST_DATA_DIR) + "/anim.gif"));
    QVERIFY(view->getCurrentFileDetails().isMovieLoaded);
    QCOMPARE(view->getZoomLevel(), 1.0); // 300x200 fits: actual size
    verifyFittedAndCentred(view);
    // Past 3x the fit (where the expensive scaling stops) and back, with frames advancing.
    view->setZoomLevel(4.0);
    QTest::qWait(350);
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 4.0));
    view->setZoomLevel(1.0);
    QTest::qWait(150);
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1.0));
    const QRectF rect = view->viewportTransform().mapRect(view->scene()->itemsBoundingRect());
    QVERIFY(qAbs(rect.width() - 300) <= 1.0);
}

void ViewBehaviourTests::svgFitsAndZooms()
{
    const QString svgPath = dir.filePath("shape.svg");
    QFile svg(svgPath);
    QVERIFY(svg.open(QIODevice::WriteOnly));
    svg.write("<svg xmlns='http://www.w3.org/2000/svg' width='2000' height='1000'>"
              "<rect width='2000' height='1000' fill='orange'/></svg>");
    svg.close();

    // qView renders SVGs at a size relative to the screen, so only check the fit.
    QVERIFY(load(svgPath));
    verifyFittedAndCentred(view);
    view->setZoomLevel(view->getZoomLevel() * 4);
    QTest::qWait(150);
    view->setZoomLevel(1.0);
    QTest::qWait(150);
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 1.0));
}

void ViewBehaviourTests::fullscreenEnlargesSmallImage()
{
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *windowView = window.findChild<QVGraphicsView *>();
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(smallPath);
    QVERIFY(!spy.isEmpty() || spy.wait(10000));
    QVERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QCOMPARE(windowView->getZoomLevel(), 1.0);

    window.toggleFullScreen();
    QTRY_VERIFY(window.windowState().testFlag(Qt::WindowFullScreen));
    QTRY_VERIFY(windowView->getZoomLevel() > 1.5);
    verifyFittedAndCentred(windowView);

    window.toggleFullScreen();
    QTRY_VERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QTRY_COMPARE(windowView->getZoomLevel(), 1.0);

    // eog's "Expand images to fit screen" off: fullscreen keeps it at 100%.
    QSettings().setValue("options/fullscreenupscale", false);
    qvApp->getSettingsManager().loadSettings();
    window.toggleFullScreen();
    QTRY_VERIFY(window.windowState().testFlag(Qt::WindowFullScreen));
    QTest::qWait(200);
    QCOMPARE(windowView->getZoomLevel(), 1.0);
    verifyFittedAndCentred(windowView);
    window.toggleFullScreen();
    QTRY_VERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QSettings().remove("options/fullscreenupscale");
    qvApp->getSettingsManager().loadSettings();
    window.close();
}

// Image edges relative to the viewport: true if no gap shows on an axis the image covers.
static bool noGaps(QVGraphicsView *view)
{
    const QRectF rect = view->viewportTransform().mapRect(view->scene()->itemsBoundingRect());
    const QRectF viewport = view->viewport()->rect();
    const bool xOk = rect.width() <= viewport.width()
            ? qAbs(rect.center().x() - viewport.center().x()) <= 1.0
            : rect.left() <= 0.5 && rect.right() >= viewport.right() - 0.5;
    const bool yOk = rect.height() <= viewport.height()
            ? qAbs(rect.center().y() - viewport.center().y()) <= 1.0
            : rect.top() <= 0.5 && rect.bottom() >= viewport.bottom() - 0.5;
    return xOk && yOk;
}

void ViewBehaviourTests::panningNeverLeavesGap()
{
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    QWidget *viewport = view->viewport();
    // Left-drag far past the edge, in several moves.
    QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(500, 400));
    for (int i = 1; i <= 20; i++) {
        const QPoint p(500 + i * 300, 400 + i * 300);
        QMouseEvent move(QEvent::MouseMove, QPointF(p), QPointF(viewport->mapToGlobal(p)),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(viewport, &move);
        QVERIFY(noGaps(view));
    }
    QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(6500, 6400));
    // Wheel-scroll far the other way (Ctrl + wheel scrolls vertically, Shift sideways).
    for (int i = 0; i < 200; i++) {
        wheel(QPoint(500, 400), -120, Qt::ControlModifier);
        wheel(QPoint(500, 400), -120, Qt::ShiftModifier);
    }
    QVERIFY(noGaps(view));
    // Middle-drag too.
    QTest::mousePress(viewport, Qt::MiddleButton, Qt::NoModifier, QPoint(500, 400));
    QMouseEvent move(QEvent::MouseMove, QPointF(9000, 9000),
                     QPointF(viewport->mapToGlobal(QPoint(9000, 9000))), Qt::NoButton,
                     Qt::MiddleButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &move);
    QTest::mouseRelease(viewport, Qt::MiddleButton, Qt::NoModifier, QPoint(9000, 9000));
    QVERIFY(noGaps(view));
    QCOMPARE(view->getZoomLevel(), 1.0);
}

void ViewBehaviourTests::middleButtonIgnoredWhenNotMovable()
{
    QVERIFY(load(largePath));
    QVERIFY(!view->isImageMovable());
    const int x = view->horizontalScrollBar()->value();
    QTest::mousePress(view->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(300, 200));
    QMouseEvent move(QEvent::MouseMove, QPointF(100, 100),
                     QPointF(view->viewport()->mapToGlobal(QPoint(100, 100))), Qt::NoButton,
                     Qt::MiddleButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &move);
    QTest::mouseRelease(view->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(100, 100));
    QCOMPARE(view->horizontalScrollBar()->value(), x);
    QVERIFY(view->isFitted());
}

void ViewBehaviourTests::wheelScrollModeLeftDragDragsOut()
{
    if (QGuiApplication::platformName() != "offscreen")
        QSKIP("A drag needs a real pointer except on the offscreen platform");
    QSettings().setValue("options/scrollzoom", 2);
    qvApp->getSettingsManager().loadSettings();
    QVERIFY(load(largePath));
    view->setZoomLevel(1.0);
    QVERIFY(view->isImageMovable());
    QStringList urls;
    bool hasImage = true;
    // eog never pans with a plain left drag when the wheel scrolls: the file is dragged out.
    const bool started = dragFrom(view->viewport(), &urls, &hasImage);
    QSettings().remove("options/scrollzoom");
    qvApp->getSettingsManager().loadSettings();
    QVERIFY(started);
}

void ViewBehaviourTests::toggleFitLeavesZoomAlone()
{
    QVERIFY(load(largePath));
    QVERIFY(view->isFitted());
    const qreal fit = view->getZoomLevel();

    // Like eog's toggle-zoom-fit: leave fit mode without changing the zoom or position...
    const QRectF before = imageRectInViewport();
    view->toggleFit();
    QVERIFY(!view->isFitted());
    QCOMPARE(view->getZoomLevel(), fit);
    QCOMPARE(imageRectInViewport(), before);

    // ...so a resize keeps the zoom instead of refitting.
    view->resize(800, 600);
    QTRY_COMPARE(view->viewport()->width(), 800);
    QCOMPARE(view->getZoomLevel(), fit);

    // Toggling again fits to the new size.
    view->toggleFit();
    QVERIFY(view->isFitted());
    QVERIFY(view->getZoomLevel() < fit);

    // A new image is always fitted again, as eog_scroll_view_set_image does.
    view->toggleFit();
    QVERIFY(load(smallPath));
    QVERIFY(view->isFitted());
}

void ViewBehaviourTests::mainWindowEogKeys()
{
    MainWindow window;
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    // Window shortcuts fire only in the active window.
    window.activateWindow();
    if (!QTest::qWaitForWindowActive(&window))
        QSKIP("The window could not be made active on this platform");
    auto *windowView = window.findChild<QVGraphicsView *>();
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(largePath);
    QVERIFY(!spy.isEmpty() || spy.wait(10000));
    QVERIFY(windowView->isFitted());
    const qreal fit = windowView->getZoomLevel();

    // F leaves fit at the same zoom, and F again fits.
    QTest::keyClick(&window, Qt::Key_F);
    QVERIFY(!windowView->isFitted());
    QCOMPARE(windowView->getZoomLevel(), fit);
    QTest::keyClick(&window, Qt::Key_F);
    QVERIFY(windowView->isFitted());

    // Ctrl+0 and keypad 1 are 100%, like eog's zoom-normal keys.
    QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier);
    QCOMPARE(windowView->getZoomLevel(), 1.0);
    windowView->resetScale();
    QTest::keyClick(&window, Qt::Key_1, Qt::KeypadModifier);
    QCOMPARE(windowView->getZoomLevel(), 1.0);
    windowView->resetScale();
    QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier | Qt::KeypadModifier);
    QCOMPARE(windowView->getZoomLevel(), 1.0);

    // Keypad + and - step like = and -, as eog's KP_Add and KP_Subtract do.
    QTest::keyClick(&window, Qt::Key_Plus, Qt::KeypadModifier);
    QVERIFY(qFuzzyCompare(windowView->getZoomLevel(), 1.05));
    QTest::keyClick(&window, Qt::Key_Minus, Qt::KeypadModifier);
    QVERIFY(qFuzzyCompare(windowView->getZoomLevel(), 1.0));
}

// eog binds F11 to win.view-fullscreen (eog-application.c).
void ViewBehaviourTests::f11TogglesFullscreen()
{
    auto &actions = qvApp->getActionManager();
    QVERIFY(actions.getAction("fullscreen")->shortcuts().contains(QKeySequence(Qt::Key_F11)));
    QVERIFY(!actions.getAction("flip")->shortcuts().contains(QKeySequence(Qt::Key_F11)));

    auto *window = new MainWindow;
    const auto closeWindow = qScopeGuard([window]() { window->close(); });
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->activateWindow();
    if (!QTest::qWaitForWindowActive(window))
        QSKIP("The window could not be made active on this platform");
    QVERIFY(!window->windowState().testFlag(Qt::WindowFullScreen));
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(window->windowState().testFlag(Qt::WindowFullScreen));
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(!window->windowState().testFlag(Qt::WindowFullScreen));
}

void ViewBehaviourTests::dragOutMoveShowsNextFile()
{
    QTemporaryDir folder;
    QTemporaryDir elsewhere;
    QVERIFY(folder.isValid() && elsewhere.isValid());
    const QString first = folder.filePath("a.png");
    const QString second = folder.filePath("b.png");
    QVERIFY(QFile::copy(smallPath, first));
    QVERIFY(QFile::copy(smallPath, second));
    // A third file shows a double removal (drag-out and the folder watch both acting) as a skip.
    QVERIFY(QFile::copy(smallPath, folder.filePath("c.png")));

    MainWindow window;
    // Close even if a check fails: closeEvent untracks the menus, as in the app.
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *windowView = window.findChild<QVGraphicsView *>();
    const auto current = [windowView]() {
        return windowView->getCurrentFileDetails().fileInfo.absoluteFilePath();
    };
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(first);
    QVERIFY(!spy.isEmpty() || spy.wait(10000));
    QCOMPARE(current(), first);

    // A copy or link leaves the file, and the viewer, as they were.
    windowView->dragOutFinished(first, Qt::CopyAction);
    QTest::qWait(50);
    QCOMPARE(current(), first);

    // The drop target moved the file away: show the next one, as after deleting it in qView.
    spy.clear();
    QVERIFY(QFile::rename(first, elsewhere.filePath("a.png")));
    windowView->dragOutFinished(first, Qt::MoveAction);
    QTRY_COMPARE(current(), second);

    // A target that removes the file only after reporting the move is caught a moment later.
    QVERIFY(QFile::rename(elsewhere.filePath("a.png"), first));
    window.openFile(first);
    QTRY_COMPARE(current(), first);
    windowView->dragOutFinished(first, Qt::MoveAction);
    QCOMPARE(current(), first);
    QVERIFY(QFile::rename(first, elsewhere.filePath("a.png")));
    QTRY_COMPARE_WITH_TIMEOUT(current(), second, 3000);
}

// Opens `path` in `window` and waits for it to be on show.
static bool openAndWait(MainWindow &window, QVGraphicsView *windowView, const QString &path)
{
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(path);
    if (spy.isEmpty() && !spy.wait(10000))
        return false;
    return QTest::qWaitFor([&]() {
        return windowView->getCurrentFileDetails().fileInfo.absoluteFilePath() == path;
    });
}

void ViewBehaviourTests::folderWatchFollowsDisk()
{
    // eog's list store watches the folder: files that appear join the list, and a file that
    // disappears leaves it; if it was on show, the next one is shown.
    QTemporaryDir folder;
    QTemporaryDir elsewhere;
    QVERIFY(folder.isValid() && elsewhere.isValid());
    for (const char *name : { "a.png", "b.png", "c.png", "d.png" })
        QVERIFY(QFile::copy(smallPath, folder.filePath(name)));

    MainWindow window;
    // Close even if a check fails: closeEvent untracks the menus, as in the app.
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *windowView = window.findChild<QVGraphicsView *>();
    const auto current = [windowView]() {
        return windowView->getCurrentFileDetails().fileInfo.absoluteFilePath();
    };
    const auto count = [windowView]() {
        return windowView->getCurrentFileDetails().folderFileInfoList.size();
    };
    QVERIFY(openAndWait(window, windowView, folder.filePath("b.png")));
    QCOMPARE(count(), 4);

    // Another file removed: the list shrinks, the image on show stays.
    QVERIFY(QFile::remove(folder.filePath("c.png")));
    QTRY_COMPARE(count(), 3);
    QCOMPARE(current(), folder.filePath("b.png"));
    QCOMPARE(windowView->getCurrentFileDetails().loadedIndexInFolder, 1);

    // A file added: it joins the list.
    QVERIFY(QFile::copy(smallPath, folder.filePath("e.png")));
    QTRY_COMPARE(count(), 4);
    QCOMPARE(current(), folder.filePath("b.png"));

    // The file on show moved away by another program: the next one is shown, without a skip.
    QVERIFY(QFile::rename(folder.filePath("b.png"), elsewhere.filePath("b.png")));
    QTRY_COMPARE(current(), folder.filePath("d.png"));
    QTRY_COMPARE(count(), 3);

    // A burst of new files is one refresh of the listing.
    QSignalSpy refreshes(windowView, &QVGraphicsView::folderListChanged);
    for (int i = 0; i < 100; i++) {
        QVERIFY(QFile::copy(smallPath, folder.filePath(QString("burst%1.png").arg(i))));
        // Let the events arrive while the copy is still going, as with a real file manager.
        if (i % 10 == 9)
            QTest::qWait(20);
    }
    QTRY_COMPARE(count(), 103);
    QTest::qWait(600);
    QCOMPARE(refreshes.size(), 1);
    QCOMPARE(current(), folder.filePath("d.png"));
}

void ViewBehaviourTests::folderWatchKeepsQViewOwnChanges()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    // Noise decodes slowly, so a load is still running when the folder watch reacts.
    QImage noise(9000, 6000, QImage::Format_RGB32);
    auto *random = QRandomGenerator::global();
    for (int y = 0; y < noise.height(); y++)
        random->fillRange(reinterpret_cast<quint32 *>(noise.scanLine(y)), noise.width());
    QVERIFY(noise.save(folder.filePath("a.jpg"), "JPG", 90));
    for (const char *name : { "b.jpg", "c.jpg", "d.jpg" })
        QVERIFY(QFile::copy(folder.filePath("a.jpg"), folder.filePath(name)));

    MainWindow window;
    // Close even if a check fails: closeEvent untracks the menus, as in the app.
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *windowView = window.findChild<QVGraphicsView *>();
    const auto current = [windowView]() {
        return windowView->getCurrentFileDetails().fileInfo.absoluteFilePath();
    };
    QVERIFY(openAndWait(window, windowView, folder.filePath("b.jpg")));
    QTest::qWait(1000); // let neighbour preloading finish

    // qView's rename: the file is renamed, then the new name is opened. The viewer must end
    // on the renamed file, not on a neighbour of the old name, even when the folder watch
    // reacts while the renamed file is still loading.
    const QString renamed = folder.filePath("b2.jpg");
    QSignalSpy removals(windowView, &QVGraphicsView::currentFileRemoved);
    QVERIFY(QFile::rename(folder.filePath("b.jpg"), renamed));
    QTest::qWait(150);
    window.openFile(renamed);
    QTRY_COMPARE_WITH_TIMEOUT(current(), renamed, 10000);
    QTest::qWait(600);
    QCOMPARE(current(), renamed);
    QCOMPARE(removals.size(), 0); // never closed in between

    // qView's own delete shows the next file once, not the one after it.
    window.deleteFile(true);
    QTRY_COMPARE_WITH_TIMEOUT(current(), folder.filePath("c.jpg"), 10000);
    QTest::qWait(600);
    QCOMPARE(current(), folder.filePath("c.jpg"));
    QTRY_COMPARE(windowView->getCurrentFileDetails().folderFileInfoList.size(), 3);
}

void ViewBehaviourTests::folderWatchLastFileAndFolderRemoved()
{
    auto *folder = new QTemporaryDir;
    QVERIFY(folder->isValid());
    const QString only = folder->filePath("only.png");
    QVERIFY(QFile::copy(smallPath, only));

    MainWindow window;
    // Close even if a check fails: closeEvent untracks the menus, as in the app.
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *windowView = window.findChild<QVGraphicsView *>();
    const auto current = [windowView]() {
        return windowView->getCurrentFileDetails().fileInfo.absoluteFilePath();
    };
    QVERIFY(openAndWait(window, windowView, only));

    // The last file leaves: the window is empty, as in eog.
    QVERIFY(QFile::remove(only));
    QTRY_VERIFY(current().isEmpty());
    QVERIFY(!windowView->getCurrentFileDetails().isPixmapLoaded);

    // Open a file again for the next case.
    QVERIFY(QFile::copy(smallPath, only));
    QVERIFY(openAndWait(window, windowView, only));

    // The whole folder removed: the window is empty, and nothing fails.
    delete folder;
    QTRY_VERIFY(current().isEmpty());
}

void ViewBehaviourTests::folderWatchLastInListShowsNewLast()
{
    // eog shows the image at the removed one's position, or the new last image if the removed
    // one was last; it does not wrap round. Checked with folder looping on and off.
    for (const bool loop : { true, false }) {
        QSettings().setValue("options/loopfoldersenabled", loop);
        qvApp->getSettingsManager().loadSettings();
        QTemporaryDir folder;
        QTemporaryDir elsewhere;
        QVERIFY(folder.isValid() && elsewhere.isValid());
        for (const char *name : { "a.png", "b.png", "c.png" })
            QVERIFY(QFile::copy(smallPath, folder.filePath(name)));

        MainWindow window;
        const auto closeWindow = qScopeGuard([&window]() { window.close(); });
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *windowView = window.findChild<QVGraphicsView *>();
        const auto current = [windowView]() {
            return windowView->getCurrentFileDetails().fileInfo.absoluteFilePath();
        };
        QVERIFY(openAndWait(window, windowView, folder.filePath("c.png")));
        QVERIFY(QFile::rename(folder.filePath("c.png"), elsewhere.filePath("c.png")));
        QTRY_COMPARE(current(), folder.filePath("b.png"));
        QTest::qWait(400);
        QCOMPARE(current(), folder.filePath("b.png"));
    }
    QSettings().remove("options/loopfoldersenabled");
    qvApp->getSettingsManager().loadSettings();
}

void ViewBehaviourTests::zoomSignalFollowsEveryPath()
{
    QVERIFY(load(largePath));
    QSignalSpy spy(view, &QVGraphicsView::zoomLevelChanged);
    const auto check = [&](const char *what) {
        if (spy.isEmpty())
            QFAIL(QByteArray("no signal after ") + what);
        const qreal last = spy.last().first().toReal();
        if (!qFuzzyCompare(last, view->getZoomLevel()))
            QFAIL(QByteArray("stale level after ") + what);
        spy.clear();
    };
    const QPoint centre = view->viewport()->rect().center();

    wheel(centre, 120);
    check("wheel");
    view->zoomIn();
    check("zoomIn");
    view->zoomInToNextLevel();
    check("zoomInToNextLevel");
    view->setZoomLevel(2.0);
    check("setZoomLevel");
    view->toggleFit();
    check("toggleFit");
    view->setZoomLevel(0.5);
    spy.clear();
    view->resetScale();
    check("resetScale");
    view->originalSize();
    check("originalSize");
    view->resetScale();
    spy.clear();
    view->resize(700, 500);
    QTRY_VERIFY(!spy.isEmpty());
    check("resize refit");
    view->rotateImage(90);
    QTRY_VERIFY(!spy.isEmpty());
    check("rotate");

    // The same level again is no change.
    view->setZoomLevel(view->getZoomLevel());
    QVERIFY(spy.isEmpty());
    // The smooth rescale that follows a zoom is not a zoom change.
    view->setZoomLevel(1.5);
    spy.clear();
    QTest::qWait(400);
    QVERIFY(spy.isEmpty());
}

void ViewBehaviourTests::zoomSignalOnLoadAndClose()
{
    QSignalSpy spy(view, &QVGraphicsView::zoomLevelChanged);
    // A large image announces its fit level, never a passing 100% on the way.
    QVERIFY(load(largePath));
    QTRY_VERIFY(!spy.isEmpty());
    for (const auto &args : spy)
        QVERIFY(qFuzzyCompare(args.first().toReal(), view->getZoomLevel()));
    QVERIFY(view->getZoomLevel() < 0.5);

    // A new image of another size announces its level.
    spy.clear();
    QVERIFY(load(smallPath));
    QTRY_VERIFY(!spy.isEmpty());
    QCOMPARE(spy.last().first().toReal(), 1.0);

    // After closing, the same level on the next image is announced again.
    view->closeImage();
    spy.clear();
    QVERIFY(load(smallPath));
    QTRY_VERIFY(!spy.isEmpty());
    QCOMPARE(spy.last().first().toReal(), 1.0);
}

void ViewBehaviourTests::zoomBarControls()
{
    QVERIFY(load(largePath));
    QVZoomBar bar(view, nullptr);
    bar.show();
    QLineEdit *field = bar.zoomField();
    auto *zoomOut = bar.findChild<QToolButton *>("zoomOutButton");
    auto *zoomIn = bar.findChild<QToolButton *>("zoomInButton");
    QVERIFY(field && zoomOut && zoomIn);
    QVERIFY(bar.findChild<QToolButton *>("fullscreenButton"));
    QVERIFY(bar.findChild<QToolButton *>("gearButton"));

    // The field follows the view, as eog's entry: floor (zoom * 100 + 0.5) %.
    view->setZoomLevel(1.0);
    QCOMPARE(field->text(), QString("100%"));
    view->resetScale();
    QCOMPARE(field->text(), QVZoom::formatPercent(view->getZoomLevel()));

    // Typed values, as eog_zoom_entry_activate_cb.
    view->setZoomLevel(1.0);
    field->setFocus();
    field->setText("150");
    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(view->getZoomLevel(), 1.5);
    QCOMPARE(field->text(), QString("150%"));
    QVERIFY(!field->hasFocus()); // focus goes back to the image
    field->setText("200 %");
    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(view->getZoomLevel(), 2.0);
    // The current value typed again still reads back formatted.
    field->setText("200");
    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(field->text(), QString("200%"));
    // Anything else, Escape, or leaving the field puts the current value back.
    field->setText("abc");
    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(field->text(), QString("200%"));
    QCOMPARE(view->getZoomLevel(), 2.0);
    field->setFocus();
    field->setText("37");
    QTest::keyClick(field, Qt::Key_Escape);
    QCOMPARE(field->text(), QString("200%"));
    QCOMPARE(view->getZoomLevel(), 2.0);

    // - and + are eog's win.zoom-out / win.zoom-in: the preferred-level jumps.
    view->setZoomLevel(1.0);
    zoomIn->click();
    QCOMPARE(view->getZoomLevel(), 1 / 0.75);
    zoomOut->click();
    zoomOut->click();
    QCOMPARE(view->getZoomLevel(), 1 / 1.5);
    QCOMPARE(zoomIn->toolTip(), QString("Enlarge the image"));
    QCOMPARE(zoomOut->toolTip(), QString("Shrink the image"));
    QCOMPARE(bar.findChild<QToolButton *>("fullscreenButton")->toolTip(),
             QString("Show the current image in fullscreen mode"));

    // The ▾ menu: Best fit, then eog's zoom_levels.
    QMenu *menu = bar.zoomMenu();
    QStringList labels;
    for (QAction *action : menu->actions())
        if (!action->isSeparator())
            labels << action->text().remove('&');
    QCOMPARE(labels,
             QStringList({ "Best fit", "33%", "50%", "100%", "133%", "200%", "500%", "1000%",
                           "1500%", "2000%" }));
    QAction *bestFit = menu->actions().first();
    QVERIFY(bestFit->isCheckable());
    emit menu->aboutToShow();
    QVERIFY(!bestFit->isChecked());
    for (QAction *action : menu->actions())
        if (action->text() == "200%")
            action->trigger();
    QCOMPARE(view->getZoomLevel(), 2.0);
    bestFit->trigger();
    QVERIFY(view->isFitted());
    emit menu->aboutToShow();
    QVERIFY(bestFit->isChecked());

    // The ⋮ menu, in eog's gear-menu order with the actions qView has.
    QStringList keys;
    for (QAction *action : bar.gearMenu()->actions()) {
        if (action->isSeparator())
            continue;
        keys << (action->menu() ? action->menu()->menuAction()->data().toString()
                                : action->data().toStringList().value(0));
    }
    QCOMPARE(keys,
             QStringList({ "open", "openwith", "properties", "slideshow", "show", "options",
                           "about" }));
    // eog's "Image Properties" with Alt+Return, as the gear menu names it.
    for (QAction *action : bar.gearMenu()->actions()) {
        if (action->data().toStringList().value(0) != "properties")
            continue;
        QCOMPARE(action->text(), QString("Image Prope&rties"));
        QVERIFY(action->shortcuts().contains(QKeySequence(Qt::ALT | Qt::Key_Return)));
    }

    // Its buttons have eog's 16 px header bar icons.
    QCOMPARE(bar.iconSize(), QSize(16, 16));
    for (const char *name : { "zoomOutButton", "zoomInButton", "fullscreenButton", "gearButton" })
        QCOMPARE(bar.findChild<QToolButton *>(name)->iconSize(), QSize(16, 16));

    // Nothing in the bar takes focus except the field, on click.
    for (QToolButton *button : bar.findChildren<QToolButton *>()) {
        QCOMPARE(button->focusPolicy(), Qt::NoFocus);
        QVERIFY(!button->icon().isNull() || !button->text().isEmpty());
    }
    QCOMPARE(field->focusPolicy(), Qt::ClickFocus);
    // The ▾ that opens the level menu is drawn even without an icon theme.
    auto *dropAction = field->findChild<QAction *>("zoomMenuAction");
    QVERIFY(dropAction && !dropAction->icon().isNull());
    // The ⋮ button draws no menu arrow (eog's has none).
    QCOMPARE(bar.findChild<QToolButton *>("gearButton")->menu(), nullptr);
    QVERIFY(!bar.isMovable());
    QVERIFY(!bar.isFloatable());
    QVERIFY(!bar.toggleViewAction()->isVisible());
}

void ViewBehaviourTests::zoomBarWithoutImage()
{
    view->closeImage();
    QVZoomBar bar(view, nullptr);
    QVERIFY(!bar.zoomField()->isEnabled());
    QVERIFY(!bar.findChild<QToolButton *>("zoomInButton")->isEnabled());
    QVERIFY(!bar.findChild<QToolButton *>("zoomOutButton")->isEnabled());
    // Triggering the menu entries with nothing loaded does nothing harmful.
    for (QAction *action : bar.zoomMenu()->actions())
        action->trigger();
    QVERIFY(load(smallPath));
    QVERIFY(bar.zoomField()->isEnabled());
    QCOMPARE(bar.zoomField()->text(), QString("100%"));
    view->closeImage();
    QVERIFY(!bar.zoomField()->isEnabled());
    QVERIFY(bar.zoomField()->text().isEmpty());
}

void ViewBehaviourTests::zoomBarLimitsLikeEog()
{
    // eog's view_zoom_changed_cb: zoom in is off at the maximum, zoom out at the minimum.
    QVERIFY(load(smallPath));
    QVZoomBar bar(view, nullptr);
    auto *zoomIn = bar.findChild<QToolButton *>("zoomInButton");
    auto *zoomOut = bar.findChild<QToolButton *>("zoomOutButton");
    view->setZoomLevel(QVZoom::maxZoom);
    QVERIFY(!zoomIn->isEnabled());
    QVERIFY(zoomOut->isEnabled());
    view->setZoomLevel(0.001); // clamped to the image's minimum
    QVERIFY(zoomIn->isEnabled());
    QVERIFY(!zoomOut->isEnabled());
    view->setZoomLevel(1.0);
    QVERIFY(zoomIn->isEnabled() && zoomOut->isEnabled());
    QVERIFY(bar.zoomField()->isEnabled());
}

// A main window, shown and active, with `path` open. Returns nullptr if the platform cannot
// make the window active (shortcuts then cannot fire).
static QVGraphicsView *openInActiveWindow(MainWindow &window, const QString &path)
{
    window.show();
    if (!QTest::qWaitForWindowExposed(&window))
        return nullptr;
    window.activateWindow();
    if (!QTest::qWaitForWindowActive(&window))
        return nullptr;
    auto *windowView = window.findChild<QVGraphicsView *>();
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(path);
    if (spy.isEmpty() && !spy.wait(10000))
        return nullptr;
    return windowView;
}

void ViewBehaviourTests::mainWindowZoomBar()
{
    MainWindow window;
    // On the stack here, and closed mid-test: don't let close delete it.
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    auto *bar = window.findChild<QVZoomBar *>();
    QVERIFY(bar);
    QCOMPARE(window.toolBarArea(bar), Qt::TopToolBarArea);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(bar->isVisible());

    // With nothing open the ⋮ entries that need an image are off; after a load they are on.
    const auto entry = [bar](const QString &key) -> QAction * {
        for (QAction *action : bar->gearMenu()->actions()) {
            const QString actionKey = action->menu()
                    ? action->menu()->menuAction()->data().toString()
                    : action->data().toStringList().value(0);
            if (actionKey == key)
                return action;
        }
        return nullptr;
    };
    window.disableActions();
    QVERIFY(!entry("properties")->isEnabled());
    QVERIFY(!entry("openwith")->isEnabled());
    auto *windowView = window.findChild<QVGraphicsView *>();
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(largePath);
    QVERIFY(!spy.isEmpty() || spy.wait(10000));
    QTRY_VERIFY(entry("properties")->isEnabled());
    QVERIFY(entry("openwith")->isEnabled());

    // The ⋮ menu's Open With is filled in for this window like its other Open With menus.
    QMenu *gearOpenWith = entry("openwith")->menu();
    QMenu *otherOpenWith = nullptr;
    for (QMenu *menu : qvApp->getActionManager().getAllClonesOfMenu("openwith", &window))
        if (menu != gearOpenWith)
            otherOpenWith = menu;
    QVERIFY(gearOpenWith && otherOpenWith);
    const auto entries = [](QMenu *menu) {
        QStringList list;
        for (QAction *action : menu->actions())
            list << action->text() + (action->isVisible() ? "" : " (hidden)");
        return list;
    };
    // Filled in off the main thread; main() installs a known image viewer to wait for.
    QTRY_VERIFY_WITH_TIMEOUT(entries(otherOpenWith).contains(fakeViewerName), 10000);
    QTRY_COMPARE(entries(gearOpenWith), entries(otherOpenWith));
    QCOMPARE(bar->zoomField()->text(), QVZoom::formatPercent(windowView->getZoomLevel()));

    // Choosing an entry acts on this window: Image Properties shows the side pane, and
    // hides it again.
    auto *pane = window.findChild<QVSidePane *>("sidePane");
    QVERIFY(!pane->isVisible());
    entry("properties")->trigger();
    QTRY_VERIFY(pane->isVisible());
    entry("properties")->trigger();
    QTRY_VERIFY(!pane->isVisible());

    // The ▾ list acts on this window's image.
    for (QAction *action : bar->zoomMenu()->actions())
        if (action->text() == "50%")
            action->trigger();
    QCOMPARE(windowView->getZoomLevel(), 0.5);
    QCOMPARE(bar->zoomField()->text(), QString("50%"));

    // No menu offers to hide the bar.
    QVERIFY(window.createPopupMenu() == nullptr);
    QCOMPARE(bar->contextMenuPolicy(), Qt::PreventContextMenu);

    // Fullscreen hides the bar; leaving shows it again.
    bar->findChild<QToolButton *>("fullscreenButton")->click();
    QTRY_VERIFY(window.windowState().testFlag(Qt::WindowFullScreen));
    QTRY_VERIFY(!bar->isVisible());
    window.toggleFullScreen();
    QTRY_VERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QTRY_VERIFY(bar->isVisible());

    // A second window's bar keeps working after the first closes.
    auto *second = new MainWindow;
    second->show();
    QVERIFY(QTest::qWaitForWindowExposed(second));
    QSignalSpy secondSpy(second->findChild<QVGraphicsView *>(), &QVGraphicsView::fileChanged);
    second->openFile(smallPath);
    QVERIFY(!secondSpy.isEmpty() || secondSpy.wait(10000));
    window.close();
    QTest::qWait(50);
    auto *secondBar = second->findChild<QVZoomBar *>();
    QAction *info = nullptr;
    for (QAction *action : secondBar->gearMenu()->actions())
        if (action->data().toStringList().value(0) == "properties")
            info = action;
    QVERIFY(info && info->isEnabled());
    auto *secondPane = second->findChild<QVSidePane *>("sidePane");
    info->trigger();
    QTRY_VERIFY(secondPane->isVisible());
    info->trigger();
    QTRY_VERIFY(!secondPane->isVisible());
    second->close();
}

void ViewBehaviourTests::mainWindowZoomBarKeys()
{
    MainWindow window;
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    QVGraphicsView *windowView = openInActiveWindow(window, largePath);
    if (!windowView)
        QSKIP("The window could not be made active on this platform");
    auto *bar = window.findChild<QVZoomBar *>();
    QLineEdit *field = bar->zoomField();

    // The window's own keys still work with the bar there (no clash with the ⋮ clones).
    QTest::keyClick(&window, Qt::Key_I);
    QTRY_VERIFY(window.findChild<QVInfoDialog *>()->isVisible());
    window.findChild<QVInfoDialog *>()->close();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    // Click the field: it takes focus. Type a zoom, Enter: applied, focus back, F works.
    QTest::mouseClick(field, Qt::LeftButton);
    QTRY_VERIFY(field->hasFocus());
    field->selectAll();
    QTest::keyClicks(field, "150");
    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(windowView->getZoomLevel(), 1.5);
    QVERIFY(!field->hasFocus());
    QVERIFY(!windowView->isFitted());
    QTest::keyClick(&window, Qt::Key_F); // F reaches the window: the image is fitted
    QVERIFY(windowView->isFitted());

    // While typing, Escape and the arrow keys belong to the field, not the window.
    const qreal before = windowView->getZoomLevel();
    const QString beforeFile = windowView->getCurrentFileDetails().fileInfo.absoluteFilePath();
    QTest::mouseClick(field, Qt::LeftButton);
    QTRY_VERIFY(field->hasFocus());
    field->selectAll();
    QTest::keyClicks(field, "37");
    const QSize beforeSize = windowView->getCurrentFileDetails().loadedPixmapSize;
    for (const Qt::Key key : { Qt::Key_Up, Qt::Key_Left, Qt::Key_Right, Qt::Key_Down })
        QTest::keyClick(QApplication::focusWidget(), key);
    QTest::qWait(300);
    QCOMPARE(windowView->getCurrentFileDetails().fileInfo.absoluteFilePath(), beforeFile);
    // Up and Down rotate in qView: a rotated 4000 x 3000 image would be 3000 x 4000.
    QCOMPARE(windowView->getCurrentFileDetails().loadedPixmapSize, beforeSize);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
    QVERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QCOMPARE(field->text(), QVZoom::formatPercent(before));
    QCOMPARE(windowView->getZoomLevel(), before);
    QVERIFY(!field->hasFocus());

    // Clicking the image leaves the field and puts the value back.
    QTest::mouseClick(field, Qt::LeftButton);
    QTRY_VERIFY(field->hasFocus());
    field->selectAll();
    QTest::keyClicks(field, "37");
    windowView->setFocus(Qt::MouseFocusReason);
    QTRY_COMPARE(field->text(), QVZoom::formatPercent(before));
}

void ViewBehaviourTests::zoomBarWindowControls()
{
    // The system title bar is off by default: the bar carries the title and window buttons.
    QCOMPARE(qvApp->getSettingsManager().getBool(SettingsManager::Setting::SystemTitleBar), false);

    QVZoomBar bar(view, nullptr);
    QVERIFY(!bar.hasWindowControls());
    auto *close = bar.findChild<QToolButton *>("closeButton");
    QVERIFY(!close || close->isHidden());

    bar.setWindowControls(true);
    QVERIFY(bar.hasWindowControls());
    const QString title = QString(300, 'x') + ".png";
    bar.setTitle(title);
    const int minimumWidth = bar.controlsMinimumWidth();
    bar.setTitle("a.png");
    QCOMPARE(bar.controlsMinimumWidth(), minimumWidth);
    bar.setTitle(title);
    bar.resize(minimumWidth, bar.sizeHint().height());
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));

    // Left to right, as eog's header bar with the window buttons at the end.
    QList<QWidget *> shown;
    for (QWidget *child : bar.findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        if (child->isVisible() && child->objectName() != "qt_toolbar_ext_button")
            shown.append(child);
    std::sort(shown.begin(), shown.end(), [](QWidget *a, QWidget *b) { return a->x() < b->x(); });
    QStringList names;
    for (QWidget *child : shown)
        names << (QString(child->metaObject()->className()) == "QToolBarSeparator"
                          ? QString("separator")
                          : child->objectName());
    QCOMPARE(names,
             QStringList({ "zoomOutButton", "zoomField", "zoomInButton", "titleLabel",
                           "fullscreenButton", "gearButton", "separator", "minimizeButton",
                           "maximizeButton", "closeButton" }));

    // At the minimum width the title shortens and every control stays in the bar.
    QLabel *label = bar.titleLabel();
    QVERIFY(label);
    QCOMPARE(label->objectName(), QString("titleLabel"));
    QTRY_VERIFY(label->text().endsWith(QString::fromUtf8("…")));
    QCOMPARE(label->toolTip(), title);
    for (QWidget *child : shown)
        if (child != label)
            QVERIFY2(bar.rect().contains(child->geometry()), qPrintable(child->objectName()));
    // The title keeps its 60 px.
    QVERIFY2(label->width() >= 60, qPrintable(QString::number(label->width())));
    QCOMPARE(label->font().weight(), bar.font().weight());
    QVERIFY(label->testAttribute(Qt::WA_TransparentForMouseEvents));
    bar.setTitle("a.png");
    QTRY_COMPARE(label->text(), QString("a.png"));

    auto *maximize = bar.findChild<QToolButton *>("maximizeButton");
    bar.setMaximizedLook(true);
    QCOMPARE(maximize->toolTip(), QString("Restore"));
    bar.setMaximizedLook(false);
    QCOMPARE(maximize->toolTip(), QString("Maximize"));

    QSignalSpy minimizeSpy(&bar, &QVZoomBar::minimizeRequested);
    QSignalSpy maximizeSpy(&bar, &QVZoomBar::maximizeToggleRequested);
    QSignalSpy closeSpy(&bar, &QVZoomBar::closeRequested);
    QTest::mouseClick(bar.findChild<QToolButton *>("minimizeButton"), Qt::LeftButton);
    QTest::mouseClick(maximize, Qt::LeftButton);
    QTest::mouseClick(bar.findChild<QToolButton *>("closeButton"), Qt::LeftButton);
    QCOMPARE(minimizeSpy.count(), 1);
    QCOMPARE(maximizeSpy.count(), 1);
    QCOMPARE(closeSpy.count(), 1);

    bar.setWindowControls(false);
    // QToolBar hides an action's widget at its next layout.
    QTRY_VERIFY(bar.findChild<QToolButton *>("closeButton")->isHidden());
    QTRY_VERIFY(label->isHidden());
}

void ViewBehaviourTests::kdeConfigCascade()
{
    // Plasma's settings come from a cascade of files, as KConfig reads them: the config
    // directory's, then kdedefaults (where a global theme puts its settings, and where a setting
    // equal to it stays), then the other XDG_CONFIG_DIRS'.
    const QDir config(qEnvironmentVariable("XDG_CONFIG_HOME"));
    QVERIFY(config.mkpath("kdedefaults"));
    const QString user = config.filePath("kwinrc");
    const QString defaults = config.filePath("kdedefaults/kwinrc");
    const QByteArray oldDesktop = qgetenv("XDG_CURRENT_DESKTOP");
    const auto restore = qScopeGuard([&]() {
        QFile::remove(user);
        QFile::remove(defaults);
        qputenv("XDG_CURRENT_DESKTOP", oldDesktop);
    });
    const auto write = [](const QString &path, const QByteArray &text) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(text);
    };
    // The decoration only in kdedefaults, as a global theme sets it.
    write(user, "[Windows]\nBorderlessMaximizedWindows=false\n");
    write(defaults,
          "[org.kde.kdecoration2]\nlibrary=org.kde.kwin.aurorae\n"
          "theme=__aurorae__svg__WillowDark\nButtonsOnLeft=I\nButtonsOnRight=AX\n");
    const QStringList files = QVKdeLook::configFiles("kwinrc");
    QVERIFY(files.size() >= 2);
    QCOMPARE(files.at(0), user);
    QCOMPARE(files.at(1), defaults);
    QVKdeLook::TitleBarColors colors;
    QVDecorationConfig decoration = QVKdeLook::decorationConfig(files, colors);
    QCOMPARE(decoration.library, QString("org.kde.kwin.aurorae"));
    QCOMPARE(decoration.theme, QString("__aurorae__svg__WillowDark"));
    using Layout = QPair<QString, QString>;
    QCOMPARE(QVZoomBar::kwinButtonLayout(files), Layout("I", "AX"));

    // The config directory's file wins, key by key.
    write(user,
          "[org.kde.kdecoration2]\nlibrary=org.kde.oxygen\nButtonsOnLeft=\nButtonsOnRight=IAX\n");
    decoration = QVKdeLook::decorationConfig(QVKdeLook::configFiles("kwinrc"), colors);
    QCOMPARE(decoration.library, QString("org.kde.oxygen"));
    QCOMPARE(decoration.theme, QString("__aurorae__svg__WillowDark"));
    QCOMPARE(QVZoomBar::kwinButtonLayout(QVKdeLook::configFiles("kwinrc")),
             Layout(QString(), "IAX"));

    // The bar under Plasma sees the decoration from kdedefaults: not Breeze, so it draws no
    // Breeze buttons.
    write(user, "[Windows]\nBorderlessMaximizedWindows=false\n");
    qputenv("XDG_CURRENT_DESKTOP", "KDE");
    QVZoomBar bar(view, nullptr);
    QVERIFY(!bar.usesBreeze());
}

void ViewBehaviourTests::zoomBarKwinButtonLayout()
{
    // Under Plasma the window buttons go where KWin puts its own ([org.kde.kdecoration2]
    // ButtonsOnLeft and ButtonsOnRight in kwinrc, "MS" and "HIAX" by default). Only minimise,
    // maximise and close exist in the bar.
    using Layout = QPair<QString, QString>;
    QCOMPARE(QVZoomBar::kwinButtonLayout(QString()), Layout(QString(), "IAX"));
    QTemporaryDir own;
    QVERIFY(own.isValid());
    const auto kwinrc = [&own](const QByteArray &text) {
        const QString path = own.filePath("kwinrc");
        QFile file(path);
        file.open(QIODevice::WriteOnly | QIODevice::Truncate);
        file.write(text);
        return path;
    };
    QCOMPARE(QVZoomBar::kwinButtonLayout(kwinrc("[Windows]\nBorderless=false\n")),
             Layout(QString(), "IAX"));
    QCOMPARE(QVZoomBar::kwinButtonLayout(
                     kwinrc("[org.kde.kdecoration2]\nButtonsOnLeft=XAI\nButtonsOnRight=MSH\n")),
             Layout("XAI", QString()));
    // Unknown codes and spacers are skipped; a button named twice stays on the left.
    QCOMPARE(QVZoomBar::kwinButtonLayout(kwinrc("[org.kde.kdecoration2]\nButtonsOnLeft=X_M\n"
                                                "ButtonsOnRight=FBLIAX\n")),
             Layout("X", "IA"));
    QCOMPARE(QVZoomBar::kwinButtonLayout(
                     kwinrc("[org.kde.kdecoration2]\nButtonsOnLeft=\nButtonsOnRight=\n")),
             Layout(QString(), QString()));

    QVZoomBar bar(view, nullptr);
    bar.setWindowControls(true);
    bar.setMaximizedLook(true);
    bar.setWindowButtonLayout("XA", "I");
    bar.setTitle("a.png");
    bar.resize(bar.controlsMinimumWidth() + 100, bar.sizeHint().height());
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    const auto names = [&bar]() {
        QList<QWidget *> shown;
        for (QWidget *child : bar.findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            if (child->isVisible() && child->objectName() != "qt_toolbar_ext_button")
                shown.append(child);
        std::sort(shown.begin(), shown.end(),
                  [](QWidget *a, QWidget *b) { return a->x() < b->x(); });
        QStringList list;
        for (QWidget *child : shown)
            list << (QString(child->metaObject()->className()) == "QToolBarSeparator"
                             ? QString("separator")
                             : child->objectName());
        return list;
    };
    QTRY_COMPARE(names(),
                 QStringList({ "closeButton", "maximizeButton", "separator", "zoomOutButton",
                               "zoomField", "zoomInButton", "titleLabel", "fullscreenButton",
                               "gearButton", "separator", "minimizeButton" }));
    // Made again, the buttons keep working and the maximised look.
    auto *maximize = bar.findChild<QToolButton *>("maximizeButton");
    QCOMPARE(maximize->toolTip(), QString("Restore"));
    QSignalSpy closeSpy(&bar, &QVZoomBar::closeRequested);
    QSignalSpy minimizeSpy(&bar, &QVZoomBar::minimizeRequested);
    QTest::mouseClick(bar.findChild<QToolButton *>("closeButton"), Qt::LeftButton);
    QTest::mouseClick(bar.findChild<QToolButton *>("minimizeButton"), Qt::LeftButton);
    QCOMPARE(closeSpy.count(), 1);
    QCOMPARE(minimizeSpy.count(), 1);
    QCOMPARE(bar.findChildren<QToolButton *>("closeButton").size(), 1);

    // No buttons at all: no separators either.
    bar.setWindowButtonLayout(QString(), QString());
    QTRY_COMPARE(names(),
                 QStringList({ "zoomOutButton", "zoomField", "zoomInButton", "titleLabel",
                               "fullscreenButton", "gearButton" }));
    bar.setMaximizedLook(false);

    // A window under Plasma reads the user's kwinrc when it opens.
    const QByteArray oldDesktop = qgetenv("XDG_CURRENT_DESKTOP");
    const auto restoreDesktop = qScopeGuard([&oldDesktop]() {
        qputenv("XDG_CURRENT_DESKTOP", oldDesktop);
        QFile::remove(QDir(qEnvironmentVariable("XDG_CONFIG_HOME")).filePath("kwinrc"));
    });
    qputenv("XDG_CURRENT_DESKTOP", "KDE");
    {
        QFile file(QDir(qEnvironmentVariable("XDG_CONFIG_HOME")).filePath("kwinrc"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[org.kde.kdecoration2]\nButtonsOnLeft=XI\nButtonsOnRight=\n");
    }
    // And the colour scheme's title bar colours from kdeglobals.
    const auto removeKdeglobals = qScopeGuard([]() {
        QFile::remove(QDir(qEnvironmentVariable("XDG_CONFIG_HOME")).filePath("kdeglobals"));
    });
    {
        QFile file(QDir(qEnvironmentVariable("XDG_CONFIG_HOME")).filePath("kdeglobals"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[Colors:Header]\nBackgroundNormal=10,20,30\nForegroundNormal=200,210,220\n");
    }
    const QPair<QString, QString> expected("XI", QString());
    QCOMPARE(QVZoomBar::windowButtonLayout(), expected);
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    QVERIFY(openInActiveWindow(window, smallPath));
    auto *windowBar = window.findChild<QVZoomBar *>("zoomBar");
    QVERIFY(windowBar && windowBar->hasWindowControls());
    auto *windowClose = windowBar->findChild<QToolButton *>("closeButton");
    auto *windowMinimize = windowBar->findChild<QToolButton *>("minimizeButton");
    QVERIFY(windowClose && windowMinimize);
    QVERIFY(!windowBar->findChild<QToolButton *>("maximizeButton"));
    QVERIFY(windowBar->hasKdeLook());
    QCOMPARE(windowBar->palette().color(QPalette::Active, QPalette::Window), QColor(10, 20, 30));
    QCOMPARE(windowBar->palette().color(QPalette::Active, QPalette::WindowText),
             QColor(200, 210, 220));
    QTRY_VERIFY(windowClose->isVisible());
    QVERIFY(windowClose->x() < windowMinimize->x());
    QVERIFY(windowMinimize->x() < windowBar->findChild<QToolButton *>("zoomOutButton")->x());
    // No maximise button: maximising still works, by the window manager.
    window.showMaximized();
    QTRY_VERIFY(window.isMaximized());
    window.showNormal();
}

void ViewBehaviourTests::windowFrameEdges()
{
    // 5 px grips along the edges; within 16 px of a corner they resize both ways.
    const QSize size(800, 600);
    const auto edges = [&size](int x, int y) { return QVWindowFrame::edgesAt(size, QPoint(x, y)); };
    QCOMPARE(edges(0, 300), Qt::Edges(Qt::LeftEdge));
    QCOMPARE(edges(799, 300), Qt::Edges(Qt::RightEdge));
    QCOMPARE(edges(400, 0), Qt::Edges(Qt::TopEdge));
    QCOMPARE(edges(400, 599), Qt::Edges(Qt::BottomEdge));
    QCOMPARE(edges(2, 2), Qt::TopEdge | Qt::LeftEdge);
    QCOMPARE(edges(15, 2), Qt::TopEdge | Qt::LeftEdge);
    QCOMPARE(edges(16, 2), Qt::Edges(Qt::TopEdge));
    QCOMPARE(edges(797, 10), Qt::TopEdge | Qt::RightEdge);
    QCOMPARE(edges(2, 590), Qt::BottomEdge | Qt::LeftEdge);
    QCOMPARE(edges(5, 300), Qt::Edges());
    QCOMPARE(edges(400, 300), Qt::Edges());
    QCOMPARE(edges(-1, 300), Qt::Edges());
    QCOMPARE(edges(800, 300), Qt::Edges());
}

void ViewBehaviourTests::windowFrameLayout()
{
    auto *window = new MainWindow;
    window->resize(800, 600);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QVERIFY(window->windowFlags().testFlag(Qt::FramelessWindowHint));
    QVZoomBar *bar = window->zoomBar();
    QVERIFY(bar->hasWindowControls());
    window->setWindowTitle("title test");
    QTRY_COMPARE(bar->titleLabel()->text(), QString("title test"));

    // The grips lie on the edges, above everything else.
    const QRect r = window->rect();
    const auto grip = [window](const char *name) { return window->findChild<QWidget *>(name); };
    QVERIFY(grip("gripTop") && grip("gripBottom") && grip("gripLeft") && grip("gripRight"));
    QCOMPARE(grip("gripTop")->geometry(), QRect(0, 0, r.width(), QVWindowFrame::gripSize));
    QCOMPARE(grip("gripBottom")->geometry(),
             QRect(0, r.height() - QVWindowFrame::gripSize, r.width(), QVWindowFrame::gripSize));
    QCOMPARE(grip("gripLeft")->geometry(), QRect(0, 0, QVWindowFrame::gripSize, r.height()));
    QCOMPARE(grip("gripRight")->geometry(),
             QRect(r.width() - QVWindowFrame::gripSize, 0, QVWindowFrame::gripSize, r.height()));
    QCOMPARE(window->childAt(400, 1), grip("gripTop"));
    // Hover (QTest::mouseMove doesn't reach a hovered child on every platform plugin).
    const auto hover = [](QWidget *widget, const QPoint &pos) {
        QMouseEvent move(QEvent::MouseMove, pos, widget->mapToGlobal(pos), Qt::NoButton,
                         Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(widget, &move);
        return widget->cursor().shape();
    };
    QCOMPARE(hover(grip("gripTop"), QPoint(400, 2)), Qt::SizeVerCursor);
    QCOMPARE(hover(grip("gripLeft"), QPoint(2, 300)), Qt::SizeHorCursor);
    QCOMPARE(hover(grip("gripTop"), QPoint(2, 2)), Qt::SizeFDiagCursor);
    QCOMPARE(hover(grip("gripRight"), QPoint(2, 590)), Qt::SizeFDiagCursor);
    QCOMPARE(hover(grip("gripBottom"), QPoint(2, 2)), Qt::SizeBDiagCursor);

    // A 1 px outline on the window's edge pixels, and the rounded corners' squares.
    QWidget *outline = window->findChild<QWidget *>("frameOutline");
    QVERIFY(outline && outline->isVisible());
    QCOMPARE(outline->geometry(), r);
    auto *frame = window->findChild<QVWindowFrame *>();
    QVERIFY(frame);
    QCOMPARE(frame->cornerRadius() > 0, QVWindowPlatform::canBeSeeThrough());
    QCOMPARE(outline->mask(), QVWindowFrame::outlineMask(r, frame->cornerRadius()));
    QVERIFY(outline->testAttribute(Qt::WA_TransparentForMouseEvents));

    // Never narrower than the bar's controls.
    QCOMPARE(window->minimumWidth(), bar->controlsMinimumWidth());
    window->resize(100, 400);
    QVERIFY(window->width() >= window->minimumWidth());
    // It follows the bar when its controls grow (a larger font, another style).
    const int before = window->minimumWidth();
    QFont larger = bar->font();
    larger.setPointSizeF(larger.pointSizeF() * 2);
    bar->setFont(larger);
    QTRY_VERIFY(window->minimumWidth() > before);
    QTRY_COMPARE(window->minimumWidth(), bar->controlsMinimumWidth());
    bar->setFont(QFont());
    QTRY_COMPARE(window->minimumWidth(), bar->controlsMinimumWidth());

    // A shortened title shows the whole of it on hover (the label lets the mouse through).
    const QString longTitle = QString(300, 'y') + ".png";
    window->setWindowTitle(longTitle);
    QTRY_VERIFY(bar->titleLabel()->text().endsWith(QString::fromUtf8("…")));
    const QPoint titleInWindow =
            bar->titleLabel()->mapTo(window, bar->titleLabel()->rect().center());
    QWidget *under = window->childAt(titleInWindow);
    QVERIFY(under);
    const QPoint underPos = under->mapFrom(window, titleInWindow);
    QHelpEvent help(QEvent::ToolTip, underPos, under->mapToGlobal(underPos));
    QApplication::sendEvent(under, &help);
    QTRY_COMPARE(QToolTip::text(), longTitle);
    QToolTip::hideText();

    // Mouse on the bar's empty space (the title): double-click maximises and restores; a
    // right-click and a drag don't crash or change the state (offscreen has no system move).
    window->resize(800, 600);
    const QPoint titlePos = bar->titleLabel()->geometry().center();
    QTest::mouseDClick(bar, Qt::LeftButton, Qt::NoModifier, titlePos);
    QTRY_VERIFY(window->isMaximized());
    QTest::mouseDClick(bar, Qt::LeftButton, Qt::NoModifier, titlePos);
    QTRY_VERIFY(!window->isMaximized());
    QTest::mouseClick(bar, Qt::RightButton, Qt::NoModifier, titlePos);
    QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, titlePos);
    QTest::mouseMove(bar, titlePos + QPoint(QApplication::startDragDistance() + 5, 0));
    QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier,
                        titlePos + QPoint(QApplication::startDragDistance() + 5, 0));
    QVERIFY(!window->isMaximized());

    // Disabled controls (no image loaded) must not maximise the window either: a disabled
    // field passes its clicks on to the bar. Through the window, as real input arrives.
    for (const char *name : { "zoomInButton", "zoomField" }) {
        auto *control = bar->findChild<QWidget *>(name);
        QVERIFY(control && !control->isEnabled());
        const QPoint pos = control->mapTo(window, control->rect().center());
        QTest::mouseDClick(window->windowHandle(), Qt::LeftButton, Qt::NoModifier, pos);
        QTest::qWait(50);
        QVERIFY2(!window->isMaximized(), name);
        // Nor reach the window, where a double-click toggles fullscreen.
        QVERIFY2(!window->isFullScreen(), name);
    }
    window->close();
}

void ViewBehaviourTests::windowFrameStates()
{
    auto *window = new MainWindow;
    window->resize(800, 600);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    const QStringList frameParts = { "gripTop", "gripBottom", "gripLeft", "gripRight",
                                     "frameOutline" };
    const auto partsVisible = [window, frameParts](bool visible) {
        for (const QString &name : frameParts)
            if (window->findChild<QWidget *>(name)->isVisible() != visible)
                return false;
        return true;
    };
    auto *maximize = window->zoomBar()->findChild<QToolButton *>("maximizeButton");
    QVERIFY(partsVisible(true));

    window->showMaximized();
    QTRY_VERIFY(partsVisible(false));
    QCOMPARE(maximize->toolTip(), QString("Restore"));
    window->showNormal();
    QTRY_VERIFY(partsVisible(true));
    QCOMPARE(maximize->toolTip(), QString("Maximize"));

    window->toggleFullScreen();
    QTRY_VERIFY(partsVisible(false));
    QTRY_VERIFY(window->zoomBar()->isHidden());
    window->toggleFullScreen();
    QTRY_VERIFY(partsVisible(true));
    QTRY_VERIFY(!window->zoomBar()->isHidden());
    window->close();
}

void ViewBehaviourTests::windowFrameSetting()
{
    QSettings settings;
    settings.setValue("options/systemtitlebar", true);
    qvApp->getSettingsManager().loadSettings();

    auto *window = new MainWindow;
    QVERIFY(!window->windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY(!window->findChild<QVWindowFrame *>());
    QVERIFY(!window->zoomBar()->hasWindowControls());
    window->close();

    // A window from "New Window" follows the setting too.
    const auto before = QApplication::topLevelWidgets();
    ActionManager::actionTriggered(qvApp->getActionManager().getAction("newwindow"));
    MainWindow *created = nullptr;
    for (QWidget *widget : QApplication::topLevelWidgets()) {
        auto *w = qobject_cast<MainWindow *>(widget);
        if (w && !before.contains(w))
            created = w;
    }
    QVERIFY(created);
    QVERIFY(!created->windowFlags().testFlag(Qt::FramelessWindowHint));
    QVERIFY(!created->zoomBar()->hasWindowControls());
    created->close();

    settings.setValue("options/systemtitlebar", false);
    qvApp->getSettingsManager().loadSettings();
}

void ViewBehaviourTests::kdeTitleBarColors()
{
    QTemporaryDir own;
    QVERIFY(own.isValid());
    const auto kdeglobals = [&own](const QByteArray &text) {
        const QString path = own.filePath("kdeglobals");
        QFile file(path);
        file.open(QIODevice::WriteOnly | QIODevice::Truncate);
        file.write(text);
        return path;
    };

    // KConfig's nested groups, which QSettings mixes up.
    const auto groups = QVKdeLook::readKConfig(
            kdeglobals("[Colors:Header]\nBackgroundNormal=222,226,231\n\n"
                       "[Colors:Header][Inactive]\nBackgroundNormal=239,240,241\n"
                       "# a comment\nName[de]=x\nIcon[$e]=y\n[KDE]\nframeContrast=0.3\n"));
    QCOMPARE(groups.value("Colors:Header").value("BackgroundNormal"), QString("222,226,231"));
    QCOMPARE(groups.value("Colors:Header/Inactive").value("BackgroundNormal"),
             QString("239,240,241"));
    QVERIFY(!groups.value("Colors:Header/Inactive").contains("Name[de]"));
    QVERIFY(!groups.value("Colors:Header/Inactive").contains("Icon[$e]"));

    QPalette fallback;
    fallback.setColor(QPalette::Window, QColor(1, 2, 3));
    fallback.setColor(QPalette::WindowText, QColor(4, 5, 6));
    fallback.setColor(QPalette::Highlight, QColor(7, 8, 9));
    fallback.setColor(QPalette::HighlightedText, QColor(100, 110, 120));

    // The header set, its inactive subgroup, and the inactive negative text for the close button.
    auto colors = QVKdeLook::titleBarColors(
            kdeglobals("[Colors:Header]\nBackgroundNormal=222,226,231\nForegroundNormal=35,38,41\n"
                       "ForegroundNegative=218,68,83\n\n[Colors:Header][Inactive]\n"
                       "BackgroundNormal=239,240,241\nForegroundNormal=112,125,138\n"
                       "ForegroundNegative=200,0,0\n\n[KDE]\nframeContrast=0.3\n"
                       "[WM]\nactiveBackground=1,1,1\n"),
            fallback);
    QVERIFY(colors.fromScheme);
    QCOMPARE(colors.activeBackground, QColor(222, 226, 231));
    QCOMPARE(colors.activeForeground, QColor(35, 38, 41));
    QCOMPARE(colors.inactiveBackground, QColor(239, 240, 241));
    QCOMPARE(colors.inactiveForeground, QColor(112, 125, 138));
    QCOMPARE(colors.activeFrame, QColor(222, 226, 231));
    QCOMPARE(colors.inactiveFrame, QColor(239, 240, 241));
    QCOMPARE(colors.negative, QColor(200, 0, 0));
    QCOMPARE(colors.frameContrast, 0.3);

    // No inactive subgroup: the active colours.
    colors = QVKdeLook::titleBarColors(
            kdeglobals(
                    "[Colors:Header]\nBackgroundNormal=42,46,50\nForegroundNormal=252,252,252\n"),
            fallback);
    QCOMPARE(colors.inactiveBackground, QColor(42, 46, 50));
    QCOMPARE(colors.inactiveForeground, QColor(252, 252, 252));
    QCOMPARE(colors.negative, QColor(218, 68, 83));
    QCOMPARE(colors.frameContrast, 0.2);

    // An old scheme: [WM], with KWin's defaults (the highlight colours, a darker foreground).
    colors = QVKdeLook::titleBarColors(
            kdeglobals("[WM]\nactiveBackground=71,80,87\ninactiveBackground=239,240,241\n"
                       "frame=61,174,233\n[Colors:Window]\nForegroundNegative=237,21,2\n"),
            fallback);
    QVERIFY(colors.fromScheme);
    QCOMPARE(colors.activeBackground, QColor(71, 80, 87));
    QCOMPARE(colors.activeForeground, QColor(100, 110, 120));
    QCOMPARE(colors.inactiveBackground, QColor(239, 240, 241));
    QCOMPARE(colors.inactiveForeground, QColor(100, 110, 120).darker());
    QCOMPARE(colors.activeFrame, QColor(61, 174, 233));
    QCOMPARE(colors.inactiveFrame, QColor(61, 174, 233));
    QCOMPARE(colors.negative, QColor(237, 21, 2));

    // Neither: the window set; nothing at all, or a file that can't be read: the palette.
    colors = QVKdeLook::titleBarColors(
            kdeglobals(
                    "[Colors:Window]\nBackgroundNormal=239,240,241\nForegroundNormal=35,38,41\n"),
            fallback);
    QCOMPARE(colors.activeBackground, QColor(239, 240, 241));
    QCOMPARE(colors.activeForeground, QColor(35, 38, 41));
    for (const QString &path : { kdeglobals("[General]\nColorScheme=BreezeLight\n"), QString(),
                                 own.filePath("missing") }) {
        colors = QVKdeLook::titleBarColors(path, fallback);
        QVERIFY(!colors.fromScheme);
        QCOMPARE(colors.activeBackground, QColor(1, 2, 3));
        QCOMPARE(colors.activeForeground, QColor(4, 5, 6));
        QVERIFY(colors.negative.isValid());
    }
    // A half-written colour is no colour.
    colors = QVKdeLook::titleBarColors(
            kdeglobals("[Colors:Header]\nBackgroundNormal=42,46\nForegroundNormal=252,252,252\n"),
            fallback);
    QVERIFY(!colors.fromScheme);
    QCOMPARE(colors.activeBackground, QColor(1, 2, 3));

    // KColorUtils::mix, and Breeze's sizes.
    QCOMPARE(QVKdeLook::mix(Qt::black, Qt::white, 0), QColor(Qt::black));
    QCOMPARE(QVKdeLook::mix(Qt::black, Qt::white, 1), QColor(Qt::white));
    QCOMPARE(QVKdeLook::mix(QColor(0, 0, 0), QColor(200, 100, 50), 0.5), QColor(100, 50, 25));
    QFont font;
    QVERIFY(QVKdeLook::gridUnit(font) % 2 == 0);
    QCOMPARE(QVKdeLook::buttonSize(font), 2 * QVKdeLook::gridUnit(font));
    QCOMPARE(QVKdeLook::cornerRadius(font), 2.5 * qMax(2, QVKdeLook::gridUnit(font) / 4));
}

void ViewBehaviourTests::zoomBarKdeLook()
{
    QVZoomBar bar(view, nullptr);
    QVERIFY(!bar.hasKdeLook());
    bar.setWindowControls(true);
    bar.setWindowButtonLayout(QString(), "IAX");
    const QColor fieldBase = bar.zoomField()->palette().color(QPalette::Base);
    QVKdeLook::TitleBarColors colors;
    colors.activeBackground = QColor(40, 40, 40);
    colors.activeForeground = QColor(250, 250, 250);
    colors.inactiveBackground = QColor(60, 60, 60);
    colors.inactiveForeground = QColor(150, 150, 150);
    colors.negative = QColor(220, 0, 0);
    bar.setKdeLook(colors);
    QVERIFY(bar.hasKdeLook());
    QVERIFY(bar.autoFillBackground());
    QCOMPARE(bar.palette().color(QPalette::Active, QPalette::Window), colors.activeBackground);
    QCOMPARE(bar.palette().color(QPalette::Inactive, QPalette::Window), colors.inactiveBackground);
    QCOMPARE(bar.palette().color(QPalette::Active, QPalette::ButtonText), colors.activeForeground);
    QCOMPARE(bar.palette().color(QPalette::Inactive, QPalette::WindowText),
             colors.inactiveForeground);
    QCOMPARE(bar.titleLabel()->palette().color(QPalette::Active, QPalette::WindowText),
             colors.activeForeground);
    // The field keeps its own colours for its text.
    QCOMPARE(bar.zoomField()->palette().color(QPalette::Base), fieldBase);

    // Still the same buttons by name, made again, square and Breeze-sized.
    QStringList names;
    for (const char *name : { "minimizeButton", "maximizeButton", "closeButton" }) {
        auto *button = bar.findChild<QToolButton *>(name);
        QVERIFY2(button, name);
        QCOMPARE(bar.findChildren<QToolButton *>(name).size(), 1);
        QCOMPARE(button->sizeHint(),
                 QSize(QVKdeLook::buttonSize(button->font()),
                       QVKdeLook::buttonSize(button->font())));
        QVERIFY(button->icon().isNull());
    }
    QSignalSpy closeSpy(&bar, &QVZoomBar::closeRequested);
    QSignalSpy maximizeSpy(&bar, &QVZoomBar::maximizeToggleRequested);
    QTest::mouseClick(bar.findChild<QToolButton *>("closeButton"), Qt::LeftButton);
    QTest::mouseClick(bar.findChild<QToolButton *>("maximizeButton"), Qt::LeftButton);
    QCOMPARE(closeSpy.count(), 1);
    QCOMPARE(maximizeSpy.count(), 1);

    // Drawn as Breeze: at rest only the symbol, in the title bar's text colour. at() reads the
    // pixel at Breeze's (x, y), in its 18-unit drawing area centred in the square button.
    bar.resize(bar.controlsMinimumWidth() + 100, bar.sizeHint().height());
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    const auto draw = [](QToolButton *button) {
        QImage image(button->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        button->render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
        return image.convertToFormat(QImage::Format_ARGB32);
    };
    const auto at = [](const QImage &image, qreal x, qreal y) {
        const qreal side = qMin(image.width(), image.height());
        const qreal unit = side / 20;
        const QPointF origin((image.width() - side) / 2, (image.height() - side) / 2);
        return image.pixel((origin + QPointF((x + 1) * unit, (y + 1) * unit)).toPoint());
    };
    // The most ink within a pixel of there: a line's pixels at this size are half covered.
    const auto ink = [&at](const QImage &image, qreal x, qreal y) {
        int most = 0;
        for (const qreal dx : { -1.0, 0.0, 1.0 })
            for (const qreal dy : { -1.0, 0.0, 1.0 })
                most = qMax(most, qAlpha(at(image, x + dx, y + dy)));
        return most;
    };
    // The colours for the bar's state: an inactive window (as under Xvfb) takes its inactive ones.
    const QColor barText =
            bar.isActiveWindow() ? colors.activeForeground : colors.inactiveForeground;
    const QColor barBackground =
            bar.isActiveWindow() ? colors.activeBackground : colors.inactiveBackground;
    auto *close = bar.findChild<QToolButton *>("closeButton");
    QImage image = draw(close);
    QVERIFY(qMin(image.width(), image.height()) >= 16);
    // (Within a level or two: the pixel is not quite fully covered.)
    const QColor symbol(at(image, 9, 9));
    QVERIFY(qAbs(symbol.red() - barText.red()) <= 3);
    QVERIFY(qAbs(symbol.blue() - barText.blue()) <= 3);
    QCOMPARE(qAlpha(at(image, 9, 1)), 0);
    QCOMPARE(qAlpha(at(image, 1, 1)), 0);
    // Minimise: a chevron down, so (9, 12) is drawn and (9, 6) isn't; maximise the other way up.
    image = draw(bar.findChild<QToolButton *>("minimizeButton"));
    QVERIFY(ink(image, 9, 12) > 100);
    QCOMPARE(qAlpha(at(image, 9, 6)), 0);
    image = draw(bar.findChild<QToolButton *>("maximizeButton"));
    QVERIFY(ink(image, 9, 6) > 100);
    QCOMPARE(qAlpha(at(image, 9, 12)), 0);
    // Maximised: a diamond, whose top corner (9, 4) and bottom corner (9, 14) are both drawn.
    bar.setMaximizedLook(true);
    QCOMPARE(bar.findChild<QToolButton *>("maximizeButton")->toolTip(), QString("Restore"));
    image = draw(bar.findChild<QToolButton *>("maximizeButton"));
    QVERIFY(ink(image, 9, 4) > 100);
    QVERIFY(ink(image, 9, 14) > 100);
    QCOMPARE(qAlpha(at(image, 9, 9)), 0);
    bar.setMaximizedLook(false);
    QCOMPARE(bar.findChild<QToolButton *>("maximizeButton")->toolTip(), QString("Maximize"));

    // Pressed: the close button on a darker red disc, the cross in the bar's colour.
    close->setDown(true);
    image = draw(close);
    QCOMPARE(QColor(at(image, 9, 1.5)).rgb(), colors.negative.darker().rgb());
    // (The cross's middle is blended a little with the disc at this size.)
    const QColor middle(at(image, 9, 9));
    QVERIFY(qAbs(middle.red() - barBackground.red()) < 16);
    QVERIFY(qAbs(middle.green() - barBackground.green()) < 16);
    close->setDown(false);
    auto *minimize = bar.findChild<QToolButton *>("minimizeButton");
    minimize->setDown(true);
    image = draw(minimize);
    QCOMPARE(QColor(at(image, 9, 1.5)).rgb(), QVKdeLook::mix(barBackground, barText, 0.3).rgb());
    minimize->setDown(false);
}

void ViewBehaviourTests::windowRoundedCorners()
{
    // The outline's mask: the edge, plus the corner squares when the corners are rounded.
    const QRect r(0, 0, 100, 80);
    QCOMPARE(QVWindowFrame::outlineMask(r, 0),
             QRegion(r).subtracted(QRegion(r.adjusted(1, 1, -1, -1))));
    QRegion corners = QVWindowFrame::outlineMask(r, 5);
    QVERIFY(corners.contains(QRect(0, 0, 6, 6)));
    QVERIFY(corners.contains(QRect(94, 74, 6, 6)));
    QVERIFY(!corners.contains(QPoint(6, 6)));
    QVERIFY(!corners.contains(QPoint(50, 40)));

    // The shadow reaches under the corners: its corner tiles are r + overlap square, alpha 110
    // at the window's edge and under the cleared corner, none inside the window's curve far
    // from it (KWin draws it beneath the window there anyway).
    const int overlap = 5;
    const QImage shadow = QVWindowPlatform::shadowSource(24, 110, overlap, 5);
    QCOMPARE(shadow.size(), QSize(2 * (24 + overlap) + 1, 2 * (24 + overlap) + 1));
    QCOMPARE(qAlpha(shadow.pixel(24, 24 + overlap)), 110);
    QCOMPARE(qAlpha(shadow.pixel(24 + overlap, 24)), 110);
    QVERIFY(qAlpha(shadow.pixel(24, 24)) > 60);
    QVERIFY(qAlpha(shadow.pixel(24, 24)) < 110);
    QCOMPARE(qAlpha(shadow.pixel(24 + overlap, 24 + overlap)), 110);
    QCOMPARE(qAlpha(shadow.pixel(0, 24 + overlap)), 0);
    // Without rounding, the old look exactly.
    QCOMPARE(QVWindowPlatform::shadowSource(24, 110, 0, 0), QVWindowPlatform::shadowSource());

    // The window is see-through, rounded as Breeze rounds a window's (2.5 small spacings), where
    // it can be: not on X11 without a compositing manager (Xvfb), where it stays square.
    QSettings settings;
    settings.setValue("options/bgcolor", "#3366cc");
    qvApp->getSettingsManager().loadSettings();
    auto *window = new MainWindow;
    window->setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([window, &settings]() {
        window->close();
        delete window;
        settings.remove("options/bgcolor");
        qvApp->getSettingsManager().loadSettings();
    });
    QVGraphicsView *windowView = openInActiveWindow(*window, smallPath);
    QVERIFY(windowView);
    window->resize(500, 400);
    auto *frame = window->findChild<QVWindowFrame *>();
    QVERIFY(frame);
    if (!QVWindowPlatform::canBeSeeThrough()) {
        QVERIFY(!window->testAttribute(Qt::WA_TranslucentBackground));
        QCOMPARE(frame->cornerRadius(), 0.0);
        QSKIP("No compositing manager: the window is square");
    }
    QVERIFY(window->testAttribute(Qt::WA_TranslucentBackground));
    QCOMPARE(frame->cornerRadius(), QVKdeLook::cornerRadius(window->zoomBar()->font()));
    const int radius = qCeil(frame->cornerRadius());

    // The window as drawn, with an alpha channel: nothing outside the corners' curves, the
    // whole window opaque everywhere else (nothing left see-through by the translucent window).
    const auto drawn = [window]() {
        QImage image(window->size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        window->render(&image, QPoint(), QRegion(),
                       QWidget::DrawChildren | QWidget::DrawWindowBackground);
        return image;
    };
    const auto checkRounded = [&](const QImage &image) {
        const int w = image.width();
        const int h = image.height();
        for (const QPoint &p : { QPoint(0, 0), QPoint(w - 1, 0), QPoint(0, h - 1),
                                 QPoint(w - 1, h - 1), QPoint(1, 0), QPoint(0, 1) }) {
            if (qAlpha(image.pixel(p)) != 0)
                return QString("corner pixel %1,%2 is %3")
                        .arg(p.x())
                        .arg(p.y())
                        .arg(qAlpha(image.pixel(p)));
        }
        const int side = radius + 1;
        QRegion cornerSquares;
        for (const QPoint &corner :
             { QPoint(0, 0), QPoint(w - side, 0), QPoint(0, h - side), QPoint(w - side, h - side) })
            cornerSquares += QRect(corner, QSize(side, side));
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                if (qAlpha(image.pixel(x, y)) != 255 && !cornerSquares.contains(QPoint(x, y)))
                    return QString("pixel %1,%2 is see-through (%3)")
                            .arg(x)
                            .arg(y)
                            .arg(qAlpha(image.pixel(x, y)));
            }
        }
        // Inside each corner's curve the window is drawn.
        for (const QPoint &p : { QPoint(radius, radius), QPoint(w - 1 - radius, h - 1 - radius) })
            if (qAlpha(image.pixel(p)) != 255)
                return QString("inside the curve at %1,%2 is see-through").arg(p.x()).arg(p.y());
        return QString();
    };
    QCOMPARE(checkRounded(drawn()), QString());
    // With the side pane open too.
    window->toggleSidePane();
    QTRY_VERIFY(window->findChild<QWidget *>("sidePane")->isVisible());
    QCOMPARE(checkRounded(drawn()), QString());
    window->toggleSidePane();
    QTRY_VERIFY(!window->findChild<QWidget *>("sidePane")->isVisible());

    // The window's own pixels, as the offscreen platform keeps them: it has no alpha channel,
    // so a cleared pixel is black there. The view's background is made blue to tell them apart.
    // (Elsewhere the grab is the compositor's business.)
    if (QGuiApplication::platformName() != "offscreen")
        return;
    const auto stored = [window]() {
        QApplication::processEvents();
        return window->screen()->grabWindow(window->winId()).toImage();
    };
    const auto cornersCleared = [](const QImage &image) {
        const int w = image.width();
        const int h = image.height();
        for (const QPoint &p :
             { QPoint(0, 0), QPoint(w - 1, 0), QPoint(0, h - 1), QPoint(w - 1, h - 1) })
            if ((image.pixel(p) & 0xffffff) != 0)
                return false;
        return true;
    };
    QImage image = stored();
    QVERIFY(cornersCleared(image));
    QCOMPARE(QColor(image.pixel(image.width() / 2, image.height() - 1 - radius)),
             QColor("#3366cc"));
    // Only the image view repaints (as when panning and zooming): the corners stay cleared.
    windowView->viewport()->update();
    QVERIFY(cornersCleared(stored()));
    windowView->zoomIn();
    windowView->zoomIn();
    QVERIFY(cornersCleared(stored()));
    // Panned: the view scrolls its pixels, then draws the strip that came in.
    QScrollBar *scroll = windowView->verticalScrollBar();
    QVERIFY(scroll->maximum() > 0);
    scroll->setValue(scroll->maximum() / 2);
    QVERIFY(cornersCleared(stored()));
    windowView->horizontalScrollBar()->setValue(windowView->horizontalScrollBar()->maximum());
    QVERIFY(cornersCleared(stored()));
    window->zoomBar()->update();
    QVERIFY(cornersCleared(stored()));

    // Maximised: square, the corners drawn.
    window->showMaximized();
    QTRY_VERIFY(window->isMaximized());
    QTRY_COMPARE(qAlpha(drawn().pixel(0, 0)), 255);
    QTRY_VERIFY(!cornersCleared(stored()));
    window->showNormal();
    QTRY_VERIFY(!window->isMaximized());
    QTRY_COMPARE(checkRounded(drawn()), QString());
    QTRY_VERIFY(cornersCleared(stored()));
}

void ViewBehaviourTests::windowShadowSource()
{
    // The shadow KWin draws round the window: black, fading from alpha 110 at the window's edge
    // to nothing 24 px out (alpha = 110 * f², f = 1 - distance / 24); the centre pixel stands
    // for the window.
    const QImage image = QVWindowPlatform::shadowSource();
    QCOMPARE(image.size(), QSize(49, 49));
    QCOMPARE(image.format(), QImage::Format_ARGB32_Premultiplied);
    QCOMPARE(qAlpha(image.pixel(24, 24)), 110);
    QCOMPARE(qAlpha(image.pixel(23, 24)), qRound(110 * (23 / 24.0) * (23 / 24.0)));
    QCOMPARE(qAlpha(image.pixel(23, 24)), 101);
    QCOMPARE(qAlpha(image.pixel(24, 0)), 0);
    QCOMPARE(qAlpha(image.pixel(0, 0)), 0);
    const qreal f = 1 - std::hypot(10.0, 10.0) / 24;
    QCOMPARE(qAlpha(image.pixel(14, 34)), qRound(110 * f * f));
    for (const QPoint &p : { QPoint(24, 24), QPoint(23, 24), QPoint(14, 34) })
        QCOMPARE(image.pixel(p) & 0xffffff, 0u);
}

namespace {
// Records the window's size when it is first shown.
class FirstShowRecorder : public QObject
{
public:
    QSize size;
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Show && size.isEmpty())
            size = static_cast<QWidget *>(watched)->size();
        return false;
    }
};

QList<QVWelcomeDialog *> visibleWelcomeDialogs()
{
    QList<QVWelcomeDialog *> dialogs;
    const auto widgets = QApplication::topLevelWidgets();
    for (QWidget *widget : widgets) {
        auto *dialog = qobject_cast<QVWelcomeDialog *>(widget);
        if (dialog && dialog->isVisible())
            dialogs.append(dialog);
    }
    return dialogs;
}
} // namespace

void ViewBehaviourTests::newWindowFirstShowSize_data()
{
    QTest::addColumn<bool>("menuBar");
    QTest::addColumn<bool>("systemTitleBar");
    QTest::newRow("one bar") << false << false;
    QTest::newRow("one bar, menu bar on") << true << false;
    QTest::newRow("system title bar") << false << true;
}

void ViewBehaviourTests::newWindowFirstShowSize()
{
    // A window opened for an image appears already at eog's size (KWin reasserts the size a
    // window first had, so showing at 640 x 480 and resizing after the load can snap back).
    QFETCH(bool, menuBar);
    QFETCH(bool, systemTitleBar);
    QSettings settings;
    settings.setValue("options/menubarenabled", menuBar);
    settings.setValue("options/systemtitlebar", systemTitleBar);
    qvApp->getSettingsManager().loadSettings();
    QString mediumPath = dir.filePath("medium.png");
    QImage medium(600, 400, QImage::Format_RGB32);
    medium.fill(Qt::white);
    QVERIFY(medium.save(mediumPath));

    auto *w = QVApplication::newWindow(false);
    QVERIFY(!w->isVisible());
    FirstShowRecorder recorder;
    w->installEventFilter(&recorder);
    QVApplication::openFile(w, mediumPath, true);
    QTRY_VERIFY_WITH_TIMEOUT(w->isVisible(), 10000);
    QVERIFY(QTest::qWaitForWindowExposed(w));
    auto *windowView = w->findChild<QVGraphicsView *>();
    QVERIFY(windowView);
    QCOMPARE(recorder.size, w->size());
    // At 100% with eog's slack when that fits in 85% of the screen (Qt 5's offscreen screen
    // is 800 x 600: then the image is scaled to fit).
    const QSize needed = w->size() - windowView->viewport()->size() + QSize(652, 454);
    const QSize screen = w->screen()->size();
    if (needed.width() <= screen.width() * 0.85 && needed.height() <= screen.height() * 0.85) {
        QCOMPARE(windowView->viewport()->size(), QSize(652, 454));
        QCOMPARE(windowView->getZoomLevel(), 1.0);
    } else {
        QVERIFY(windowView->getZoomLevel() <= 1.0);
        QVERIFY(!windowView->isImageMovable());
    }
    QVERIFY(w->screen()->availableGeometry().contains(w->geometry()));

    w->removeEventFilter(&recorder);
    settings.setValue("options/menubarenabled", false);
    settings.setValue("options/systemtitlebar", false);
    qvApp->getSettingsManager().loadSettings();
    w->close();
}

void ViewBehaviourTests::newWindowShowsAfterFailedLoad_data()
{
    QTest::addColumn<QString>("path");
    QTest::newRow("missing file") << dir.filePath("does-not-exist.png");
    QTest::newRow("empty folder") << QDir(dir.path()).filePath("empty");
    QTest::newRow("broken png") << dir.filePath("broken.png");
}

void ViewBehaviourTests::newWindowShowsAfterFailedLoad()
{
    QVERIFY(QDir(dir.path()).mkpath("empty"));
    QFile broken(dir.filePath("broken.png"));
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("not a png");
    broken.close();

    QFETCH(QString, path);
    auto *w = QVApplication::newWindow(false);
    QVERIFY(!w->isVisible());
    QVApplication::openFile(w, path, true);
    QTRY_VERIFY_WITH_TIMEOUT(w->isVisible(), 10000);
    w->close();
}

void ViewBehaviourTests::newWindowWelcomeDialog()
{
    // On first launch the welcome dialog comes with the window, not before it.
    for (QVWelcomeDialog *dialog : visibleWelcomeDialogs())
        dialog->close();
    QTRY_VERIFY(visibleWelcomeDialogs().isEmpty());
    QSettings settings;
    settings.remove("firstlaunch");

    auto *w = QVApplication::newWindow(false);
    QVApplication::openFile(w, largePath, true);
    QElapsedTimer waited;
    waited.start();
    while (!w->isVisible() && waited.elapsed() < 10000) {
        QVERIFY(visibleWelcomeDialogs().isEmpty());
        QTest::qWait(5);
    }
    QVERIFY(w->isVisible());
    QTRY_COMPARE(visibleWelcomeDialogs().size(), 1);
    visibleWelcomeDialogs().constFirst()->close();
    QTRY_VERIFY(visibleWelcomeDialogs().isEmpty());
    QVERIFY(w->isVisible());

    settings.setValue("firstlaunch", true);
    w->close();
}

// eog_scroll_view's overlay: previous/next at the side edges, the rotate pair at the bottom,
// 12 px from the edges, shown on pointer movement and acting through the window's actions.
static QToolButton *overlayButton(MainWindow &window, const char *name)
{
    return window.findChild<QToolButton *>(QString::fromLatin1(name));
}

static void movePointer(QVGraphicsView *windowView, const QPoint &pos)
{
    QMouseEvent move(QEvent::MouseMove, QPointF(pos),
                     QPointF(windowView->viewport()->mapToGlobal(pos)), Qt::NoButton, Qt::NoButton,
                     Qt::NoModifier);
    QApplication::sendEvent(windowView->viewport(), &move);
}

void ViewBehaviourTests::overlayButtonsLikeEog()
{
    // A folder of its own: other tests add files next to large.png.
    QTemporaryDir pairDir;
    QVERIFY(pairDir.isValid());
    QVERIFY(QFile::copy(largePath, pairDir.filePath("a.png")));
    QVERIFY(QFile::copy(smallPath, pairDir.filePath("b.png")));

    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.resize(900, 700);
    QVGraphicsView *windowView = openInActiveWindow(window, pairDir.filePath("a.png"));
    QVERIFY(windowView);

    auto *previous = overlayButton(window, "overlayPrevious");
    auto *next = overlayButton(window, "overlayNext");
    auto *rotateLeft = overlayButton(window, "overlayRotateLeft");
    auto *rotateRight = overlayButton(window, "overlayRotateRight");
    QVERIFY(previous && next && rotateLeft && rotateRight);

    // Hidden until the pointer moves over the image; plain moves need mouse tracking.
    QVERIFY(windowView->viewport()->hasMouseTracking());
    QVERIFY(!previous->isVisible() && !next->isVisible() && !rotateLeft->isVisible());
    movePointer(windowView, QPoint(300, 300));
    QTRY_VERIFY(previous->isVisible() && next->isVisible() && rotateLeft->isVisible()
                && rotateRight->isVisible());

    // Measured from eog 50.4: 44 x 40 buttons, 12 px from the edges, the pair centred.
    const QRect viewport = windowView->viewport()->geometry();
    const auto rectIn = [windowView](QWidget *button) {
        return QRect(button->mapTo(windowView, QPoint(0, 0)), button->size());
    };
    const QRect previousRect = rectIn(previous);
    const QRect nextRect = rectIn(next);
    const QRect leftRect = rectIn(rotateLeft);
    const QRect rightRect = rectIn(rotateRight);
    QCOMPARE(previousRect.size(), QSize(44, 40));
    QCOMPARE(nextRect.size(), QSize(44, 40));
    QCOMPARE(leftRect.size(), QSize(44, 40));
    QCOMPARE(rightRect.size(), QSize(44, 40));
    QCOMPARE(previousRect.left(), viewport.left() + 12);
    QCOMPARE(nextRect.right(), viewport.right() - 12);
    QVERIFY(qAbs(previousRect.center().y() - viewport.center().y()) <= 1);
    QCOMPARE(nextRect.center().y(), previousRect.center().y());
    QCOMPARE(leftRect.bottom(), viewport.bottom() - 12);
    QCOMPARE(rightRect.left(), leftRect.right() + 1);
    QVERIFY(qAbs((leftRect.left() + rightRect.right()) / 2 - viewport.center().x()) <= 1);

    // Zooming and panning the image leaves them where they are.
    windowView->setZoomLevel(1.0);
    windowView->horizontalScrollBar()->setValue(windowView->horizontalScrollBar()->value() + 300);
    windowView->verticalScrollBar()->setValue(windowView->verticalScrollBar()->value() + 200);
    QCoreApplication::processEvents();
    QCOMPARE(rectIn(previous), previousRect);
    QCOMPARE(rectIn(next), nextRect);
    QCOMPARE(rectIn(rotateLeft), leftRect);

    // They follow the window's size.
    window.resize(1000, 760);
    QTRY_COMPARE(rectIn(next).right(), windowView->viewport()->geometry().right() - 12);

    // Rotate right turns the image a quarter (4000 x 3000 becomes 3000 x 4000).
    rotateRight->click();
    QTRY_COMPARE(windowView->getCurrentFileDetails().loadedPixmapSize, QSize(3000, 4000));
    rotateLeft->click();
    QTRY_COMPARE(windowView->getCurrentFileDetails().loadedPixmapSize, QSize(4000, 3000));

    // Next and previous go through the folder (a.png, b.png).
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    next->click();
    QTRY_VERIFY(!spy.isEmpty());
    QCOMPARE(windowView->getCurrentFileDetails().fileInfo.fileName(), QString("b.png"));
    spy.clear();
    previous->click();
    QTRY_VERIFY(!spy.isEmpty());
    QCOMPARE(windowView->getCurrentFileDetails().fileInfo.fileName(), QString("a.png"));

    // They never take the keyboard focus, and the window's keys still work while they are
    // shown (their actions are not a second, clashing copy of the shortcuts).
    QCOMPARE(previous->focusPolicy(), Qt::NoFocus);
    movePointer(windowView, QPoint(300, 300));
    QTRY_VERIFY(next->isVisible());
    spy.clear();
    QTest::keyClick(&window, Qt::Key_Right);
    QTRY_VERIFY(!spy.isEmpty());
    QCOMPARE(windowView->getCurrentFileDetails().fileInfo.fileName(), QString("b.png"));
}

void ViewBehaviourTests::overlayButtonsFade()
{
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.resize(900, 700);
    QVGraphicsView *windowView = openInActiveWindow(window, largePath);
    QVERIFY(windowView);
    auto *next = overlayButton(window, "overlayNext");
    QVERIFY(next);
    auto *hideTimer = window.findChild<QTimer *>("overlayHideTimer");
    QVERIFY(hideTimer);
    // Nothing runs while they are hidden.
    QVERIFY(!hideTimer->isActive());

    // eog's OVERLAY_FADE_OUT_TIMEOUT_MS: 2 s after the last movement, then a 1 s fade.
    QCOMPARE(hideTimer->interval(), 2000);
    QElapsedTimer clock;
    movePointer(windowView, QPoint(300, 300));
    clock.start();
    QTRY_VERIFY(next->isVisible());
    QVERIFY(hideTimer->isActive());
    QTRY_VERIFY_WITH_TIMEOUT(!next->isVisible(), 5000);
    QVERIFY(clock.elapsed() >= 2900);
    QVERIFY(!hideTimer->isActive());

    // A move during the fade brings them back for another two seconds.
    movePointer(windowView, QPoint(300, 300));
    QTRY_VERIFY(next->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!hideTimer->isActive(), 3000); // fading out now
    QVERIFY(next->isVisible());
    movePointer(windowView, QPoint(310, 300));
    QVERIFY(hideTimer->isActive());
    QTest::qWait(1500);
    QVERIFY(next->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!next->isVisible(), 5000);

    // The pointer on a button keeps them; leaving it starts the wait again.
    movePointer(windowView, QPoint(300, 300));
    QTRY_VERIFY(next->isVisible());
    QEvent enter(QEvent::Enter);
    QApplication::sendEvent(next, &enter);
    QVERIFY(!hideTimer->isActive());
    QTest::qWait(3200);
    QVERIFY(next->isVisible());
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(next, &leave);
    QVERIFY(hideTimer->isActive());
    QTRY_VERIFY_WITH_TIMEOUT(!next->isVisible(), 5000);
}

void ViewBehaviourTests::overlayButtonsWithoutImage()
{
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.disableActions();
    for (const char *name :
         { "overlayPrevious", "overlayNext", "overlayRotateLeft", "overlayRotateRight" }) {
        auto *button = overlayButton(window, name);
        QVERIFY2(button, name);
        QVERIFY2(!button->isEnabled(), name);
    }
}

// eog disables previous/next with one image in the folder, and enables them when a second
// one appears.
void ViewBehaviourTests::overlayButtonsOneImage()
{
    QTemporaryDir oneDir;
    QVERIFY(oneDir.isValid());
    QImage image(300, 200, QImage::Format_RGB32);
    image.fill(Qt::darkGreen);
    QVERIFY(image.save(oneDir.filePath("only.png")));

    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    QVGraphicsView *windowView = openInActiveWindow(window, oneDir.filePath("only.png"));
    QVERIFY(windowView);
    auto *previous = overlayButton(window, "overlayPrevious");
    auto *next = overlayButton(window, "overlayNext");
    auto *rotateRight = overlayButton(window, "overlayRotateRight");
    QVERIFY(previous && next && rotateRight);
    QTRY_VERIFY(rotateRight->isEnabled());
    QVERIFY(!previous->isEnabled());
    QVERIFY(!next->isEnabled());

    QVERIFY(image.save(oneDir.filePath("second.png")));
    QTRY_VERIFY_WITH_TIMEOUT(next->isEnabled(), 5000);
    QVERIFY(previous->isEnabled());
}

// Whether the image's part of the viewport has any grey: a black and white checker drawn
// without smoothing has none.
static bool hasGrey(QVGraphicsView *view, const QRectF &imageRect)
{
    const QImage shot = view->viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
    const qreal dpr = shot.devicePixelRatio();
    const QRect area = imageRect.toAlignedRect()
                               .adjusted(2, 2, -2, -2)
                               .intersected(QRect(0, 0, int(shot.width() / dpr) - 2,
                                                  int(shot.height() / dpr) - 2));
    for (int y = area.top(); y < area.bottom(); y += 3) {
        for (int x = area.left(); x < area.right(); x += 3) {
            const int grey = qGray(shot.pixel(int(x * dpr), int(y * dpr)));
            if (grey > 20 && grey < 235)
                return true;
        }
    }
    return false;
}

void ViewBehaviourTests::smoothingFollowsZoomDirection()
{
    // eog's "Smooth images when zoomed in" and "... zoomed out" (interpolate and extrapolate).
    QTemporaryDir own;
    QImage checker(300, 300, QImage::Format_RGB32);
    for (int y = 0; y < checker.height(); ++y)
        for (int x = 0; x < checker.width(); ++x)
            checker.setPixel(x, y, (x + y) % 2 ? qRgb(255, 255, 255) : qRgb(0, 0, 0));
    const QString path = own.filePath("checker.png");
    QVERIFY(checker.save(path));
    QVERIFY(load(path));

    const auto set = [](bool in, bool out) {
        QSettings().setValue("options/smoothzoomin", in);
        QSettings().setValue("options/smoothzoomout", out);
        qvApp->getSettingsManager().loadSettings();
    };
    const auto greyAt = [this](qreal level) {
        view->setZoomLevel(level);
        QTest::qWait(150); // the expensive rescale runs 50 ms after a zoom
        return hasGrey(view, imageRectInViewport());
    };

    set(false, true);
    QVERIFY(!greyAt(3.0));
    QVERIFY(greyAt(0.5));

    set(true, false);
    QVERIFY(greyAt(3.0));
    QVERIFY(!greyAt(0.5));

    // At exactly 100% nothing is smoothed (without display scaling; with it, eog smooths).
    set(false, false);
    QCOMPARE(greyAt(1.0), !qFuzzyCompare(view->devicePixelRatioF(), 1.0));
    set(true, true);
    if (qFuzzyCompare(view->devicePixelRatioF(), 1.0))
        QVERIFY(!greyAt(1.0));

    QSettings().remove("options/smoothzoomin");
    QSettings().remove("options/smoothzoomout");
    qvApp->getSettingsManager().loadSettings();
}

void ViewBehaviourTests::automaticOrientation()
{
    // eog's "Automatic orientation": the EXIF orientation is followed, and turning it off shows
    // the stored pixels at once (the cached copy is not reused).
    QTemporaryDir own;
    const QString path = own.filePath("rotated.jpg");
    QImage stored(40, 20, QImage::Format_RGB32);
    stored.fill(Qt::red);
    QByteArray jpeg;
    {
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        QVERIFY(stored.save(&buffer, "JPG"));
    }
    // Qt's writer turns the pixels rather than tagging them, so add an EXIF segment by hand:
    // a little-endian TIFF header and one entry, Orientation (0x0112) = 6, "rotate 90".
    const QByteArray exif = QByteArray::fromHex("ffe10022"
                                                "457869660000"
                                                "49492a0008000000"
                                                "0100"
                                                "120103000100000006000000"
                                                "00000000");
    jpeg.insert(2, exif);
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(jpeg);
    file.close();

    QVERIFY(load(path));
    QCOMPARE(view->getCurrentFileDetails().loadedPixmapSize, QSize(20, 40));

    QSettings().setValue("options/autorotate", false);
    qvApp->getSettingsManager().loadSettings();
    QTRY_COMPARE(view->getCurrentFileDetails().loadedPixmapSize, QSize(40, 20));

    QSettings().remove("options/autorotate");
    qvApp->getSettingsManager().loadSettings();
    QTRY_COMPARE(view->getCurrentFileDetails().loadedPixmapSize, QSize(20, 40));
}

void ViewBehaviourTests::slideshowLoopSequence()
{
    // eog's "Loop sequence": on (the default) the slideshow wraps round; off, it stops at the
    // last image. Plain next/previous wrap either way (eog's gallery always wraps).
    QTemporaryDir own;
    QVERIFY(own.isValid());
    for (const char *name : { "a.png", "b.png", "c.png" }) {
        QImage image(300, 200, QImage::Format_RGB32);
        image.fill(Qt::darkGreen);
        QVERIFY(image.save(own.filePath(name)));
    }
    QSettings().setValue("options/slideshowtimer", 0.1);
    QSettings().setValue("options/slideshowloop", false);
    qvApp->getSettingsManager().loadSettings();
    const auto restore = qScopeGuard([]() {
        QSettings().remove("options/slideshowtimer");
        QSettings().remove("options/slideshowloop");
        qvApp->getSettingsManager().loadSettings();
    });

    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    QVGraphicsView *windowView = openInActiveWindow(window, own.filePath("a.png"));
    QVERIFY(windowView);
    const auto shown = [windowView]() {
        return windowView->getCurrentFileDetails().fileInfo.fileName();
    };
    const auto running = [&window]() {
        const auto clones = qvApp->getActionManager().getAllClonesOfAction("slideshow", &window);
        return !clones.isEmpty() && clones.first()->text() == MainWindow::tr("Stop S&lideshow");
    };

    window.toggleSlideshow();
    QVERIFY(running());
    QTRY_COMPARE(shown(), QString("c.png"));
    QTRY_VERIFY(!running());
    QTest::qWait(400);
    QCOMPARE(shown(), QString("c.png"));

    // Next still wraps round.
    window.nextFile();
    QTRY_COMPARE(shown(), QString("a.png"));

    // Loop on: the slideshow goes past the end.
    QSettings().setValue("options/slideshowloop", true);
    qvApp->getSettingsManager().loadSettings();
    window.lastFile();
    QTRY_COMPARE(shown(), QString("c.png"));
    window.toggleSlideshow();
    QTRY_COMPARE(shown(), QString("a.png"));
    QVERIFY(running());
    window.toggleSlideshow();
}

void ViewBehaviourTests::transparentPartsLikeEog()
{
    // eog's "Transparent Parts": a check pattern by default (8 px squares of #808080 and
    // #cccccc from the image's corner, in screen pixels), a custom colour, or the background.
    QTemporaryDir own;
    QImage clear(400, 300, QImage::Format_ARGB32);
    clear.fill(Qt::transparent);
    const QString path = own.filePath("clear.png");
    QVERIFY(clear.save(path));
    QVERIFY(load(path));
    QVERIFY(view->getCurrentFileDetails().hasAlpha);

    const auto pixelAt = [this](QPointF offset) {
        const QImage shot =
                view->viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
        const QPointF point = imageRectInViewport().topLeft() + offset;
        return QColor(shot.pixel((point * shot.devicePixelRatio()).toPoint()));
    };
    QCOMPARE(pixelAt({ 3.5, 3.5 }), QColor(0x80, 0x80, 0x80));
    QCOMPARE(pixelAt({ 11.5, 3.5 }), QColor(0xcc, 0xcc, 0xcc));
    QCOMPARE(pixelAt({ 11.5, 11.5 }), QColor(0x80, 0x80, 0x80));
    // Screen pixels: the same squares at 300%.
    // Screen pixels: the same 8 px squares at 300%, counted from the image's corner (now off
    // the top left of the view).
    view->setZoomLevel(3.0);
    QTest::qWait(100);
    const QPointF corner = imageRectInViewport().topLeft();
    QVERIFY(corner.x() < 0 && corner.y() < 0);
    const int column = int(std::ceil(-corner.x() / 8)) + 2;
    const int row = int(std::ceil(-corner.y() / 8)) + 2;
    const auto square = [](int i, int j) {
        return (i + j) % 2 ? QColor(0xcc, 0xcc, 0xcc) : QColor(0x80, 0x80, 0x80);
    };
    QCOMPARE(pixelAt({ column * 8 + 3.5, row * 8 + 3.5 }), square(column, row));
    QCOMPARE(pixelAt({ (column + 1) * 8 + 3.5, row * 8 + 3.5 }), square(column + 1, row));

    QSettings().setValue("options/transparencymode", 1);
    QSettings().setValue("options/transparencycolor", "#ff0000");
    qvApp->getSettingsManager().loadSettings();
    QCOMPARE(pixelAt({ 11.5, 3.5 }), QColor(Qt::red));

    QSettings().setValue("options/transparencymode", 2);
    qvApp->getSettingsManager().loadSettings();
    QVERIFY(pixelAt({ 3.5, 3.5 }) != QColor(0x80, 0x80, 0x80));
    QVERIFY(pixelAt({ 11.5, 3.5 }) != QColor(0xcc, 0xcc, 0xcc));
    QVERIFY(pixelAt({ 11.5, 3.5 }) != QColor(Qt::red));

    QSettings().remove("options/transparencymode");
    QSettings().remove("options/transparencycolor");
    qvApp->getSettingsManager().loadSettings();

    // An opaque image has no pattern behind it.
    QVERIFY(load(smallPath));
    QVERIFY(!view->getCurrentFileDetails().hasAlpha);
}

void ViewBehaviourTests::preferencesLikeEog()
{
    // eog's Preferences: the Image View and Slideshow pages first, with eog's controls and
    // defaults; qtEog's own pages follow.
    QSettings().remove("optionspage");
    auto *dialog = new QVOptionsDialog();
    dialog->setAttribute(Qt::WA_DeleteOnClose, false);
    const auto cleanupDialog = qScopeGuard([dialog]() { delete dialog; });
    dialog->show();
    QVERIFY(QTest::qWaitForWindowExposed(dialog));

    auto *categories = dialog->findChild<QListWidget *>("categoryList");
    QVERIFY(categories);
    QCOMPARE(categories->item(0)->text(), QString("Image View"));
    QCOMPARE(categories->item(1)->text(), QString("Slideshow"));
    QCOMPARE(categories->currentRow(), 0);
    if (!qEnvironmentVariableIsEmpty("QTEOG_SHOT_DIR"))
        dialog->grab().save(qEnvironmentVariable("QTEOG_SHOT_DIR") + "/preferences.png");

    const auto checkbox = [dialog](const QString &text) -> QCheckBox * {
        for (auto *box : dialog->findChildren<QCheckBox *>())
            if (box->text() == text)
                return box;
        return nullptr;
    };
    const auto radio = [dialog](const QString &text) -> QRadioButton * {
        for (auto *button : dialog->findChildren<QRadioButton *>())
            if (button->text() == text)
                return button;
        return nullptr;
    };
    QWidget *imageView = dialog->findChild<QWidget *>("eogImageView");
    QVERIFY(imageView);
    for (const char *text :
         { "Smooth images when zoomed &out", "Smooth images when zoomed &in",
           "&Automatic orientation", "E&xpand images to fit screen", "As custom color:" }) {
        QCheckBox *box = checkbox(text);
        QVERIFY2(box, text);
        QVERIFY2(imageView->isAncestorOf(box), text);
        QVERIFY2(box->isChecked(), text); // eog's defaults
    }
    QVERIFY(radio("As check &pattern")->isChecked());
    QVERIFY(!radio("As custom c&olor:")->isChecked());
    QVERIFY(dialog->findChild<QWidget *>("eogSlideshow")->isAncestorOf(checkbox("&Loop sequence")));
    QVERIFY(checkbox("&Loop sequence")->isChecked());
    QCOMPARE(dialog->findChild<QPushButton *>("bgColorButton")->text(), QString("#000000"));

    // Saved with OK.
    checkbox("Smooth images when zoomed &in")->click();
    radio("As &background")->click();
    checkbox("&Loop sequence")->click();
    auto *buttons = dialog->findChild<QDialogButtonBox *>("buttonBox");
    buttons->button(QDialogButtonBox::Ok)->click();
    QCOMPARE(QSettings().value("options/smoothzoomin").toBool(), false);
    QCOMPARE(QSettings().value("options/transparencymode").toInt(), 2);
    QCOMPARE(QSettings().value("options/slideshowloop").toBool(), false);
    QCOMPARE(qvApp->getSettingsManager().getInt(SettingsManager::Setting::TransparencyMode), 2);

    // OK saves every option and shortcut; leave the defaults for the other tests.
    QSettings().remove("options");
    QSettings().remove("shortcuts");
    qvApp->getSettingsManager().loadSettings();
    qvApp->getShortcutManager().updateShortcuts();
}

// BMP: the size of the file depends only on the image size, so a same-size rewrite is possible.
static QByteArray imageBytes(const QSize &size, const QColor &colour)
{
    QImage image(size, QImage::Format_RGB32);
    image.fill(colour);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "BMP");
    return bytes;
}

void ViewBehaviourTests::reloadsWhenFileChangesOnDisk()
{
    // eog's image_file_changed_cb: an image another program changes is read again and shown
    // afresh (eog asks first only when the image has unsaved edits, which qtEog has none of).
    QTemporaryDir own;
    QVERIFY(own.isValid());
    const QString path = own.filePath("changing.bmp");
    QVERIFY(own.isValid());
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(imageBytes(QSize(300, 200), Qt::darkGreen));
    }
    // A neighbour, so a removal would show something else.
    {
        QFile file(own.filePath("other.bmp"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(imageBytes(QSize(50, 50), Qt::black));
    }
    QVERIFY(load(path));
    const auto size = [this]() { return view->getCurrentFileDetails().loadedPixmapSize; };
    const auto shownName = [this]() { return view->getCurrentFileDetails().fileInfo.fileName(); };
    const auto writeInPlace = [&path](const QByteArray &bytes) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(bytes);
    };

    // Written in place.
    writeInPlace(imageBytes(QSize(320, 200), Qt::darkGreen));
    QTRY_COMPARE(size(), QSize(320, 200));
    QVERIFY(view->isFitted());

    // Replaced (written to a copy, renamed over), as many editors save.
    {
        QSaveFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(imageBytes(QSize(340, 200), Qt::darkGreen));
        QVERIFY(file.commit());
    }
    QTRY_COMPARE(size(), QSize(340, 200));
    // And again: the watch follows the new file.
    {
        QSaveFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(imageBytes(QSize(360, 200), Qt::darkGreen));
        QVERIFY(file.commit());
    }
    QTRY_COMPARE(size(), QSize(360, 200));

    // The same size, new pixels (not the cached copy).
    const qint64 before = QFileInfo(path).size();
    writeInPlace(imageBytes(QSize(360, 200), Qt::darkBlue));
    QCOMPARE(QFileInfo(path).size(), before);
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(5),
                                 QFileDevice::FileModificationTime));
    }
    QTRY_COMPARE(QColor(view->getLoadedPixmap().toImage().pixel(10, 10)), QColor(Qt::darkBlue));

    // Caught half-written: the error shows, and the finished file replaces it.
    writeInPlace("not an image yet");
    QTRY_VERIFY(view->getCurrentFileDetails().errorData.hasError);
    QCOMPARE(shownName(), QString("changing.bmp"));
    writeInPlace(imageBytes(QSize(380, 200), Qt::darkGreen));
    QTRY_COMPARE(size(), QSize(380, 200));
    QVERIFY(!view->getCurrentFileDetails().errorData.hasError);

    // Deleted and written again at once: still this file, read afresh.
    QVERIFY(QFile::remove(path));
    writeInPlace(imageBytes(QSize(400, 200), Qt::darkGreen));
    QTRY_COMPARE(size(), QSize(400, 200));
    QCOMPARE(shownName(), QString("changing.bmp"));

    // A change of attributes only is not a reload.
    QTest::qWait(400);
    QSignalSpy spy(view, &QVGraphicsView::fileChanged);
    QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup));
    QTest::qWait(700);
    QCOMPARE(spy.count(), 0);

    // Still watched after all that.
    writeInPlace(imageBytes(QSize(420, 200), Qt::darkGreen));
    QTRY_COMPARE(size(), QSize(420, 200));
}

void ViewBehaviourTests::fullscreenToolbarLikeEog()
{
    // eog's fullscreen popup: in fullscreen only, the top 5 px of the screen bring a toolbar
    // down; it goes 2 s after the pointer last moved (not while the pointer is on it), and
    // the pointer is hidden with it.
    QTemporaryDir own;
    QVERIFY(own.isValid());
    for (const char *name : { "a.png", "b.png", "c.png" }) {
        QImage image(300, 200, QImage::Format_RGB32);
        image.fill(Qt::darkGreen);
        QVERIFY(image.save(own.filePath(name)));
    }
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    QVGraphicsView *windowView = openInActiveWindow(window, own.filePath("a.png"));
    QVERIFY(windowView);
    auto *toolbar = window.findChild<QFrame *>("fullscreenToolbar");
    QVERIFY(toolbar);
    QCOMPARE(toolbar->parentWidget(), windowView);
    const auto button = [&window](const char *name) {
        return window.findChild<QToolButton *>(name);
    };
    const auto shownName = [windowView]() {
        return windowView->getCurrentFileDetails().fileInfo.fileName();
    };
    auto *hideTimer = toolbar->findChild<QTimer *>("fullscreenHideTimer");
    QVERIFY(hideTimer);

    // Not in a window.
    movePointer(windowView, QPoint(300, 2));
    QTest::qWait(300);
    QVERIFY(!toolbar->isVisible());

    window.toggleFullScreen();
    QTRY_VERIFY(window.windowState().testFlag(Qt::WindowFullScreen));
    QVERIFY(!toolbar->isVisible());
    // Below the top 5 px: nothing.
    movePointer(windowView, QPoint(300, 5));
    QTest::qWait(300);
    QVERIFY(!toolbar->isVisible());
    // In them: it slides down across the top.
    movePointer(windowView, QPoint(300, 4));
    QTRY_VERIFY(toolbar->isVisible());
    QTRY_COMPARE(toolbar->pos(), QPoint(0, 0));
    QCOMPARE(toolbar->width(), windowView->width());
    if (!qEnvironmentVariableIsEmpty("QTEOG_SHOT_DIR"))
        window.grab().save(qEnvironmentVariable("QTEOG_SHOT_DIR") + "/fullscreen-toolbar.png");

    // eog's buttons, through the window's actions.
    for (const char *name :
         { "fullscreenFirst", "fullscreenPrevious", "fullscreenNext", "fullscreenLast",
           "fullscreenZoomIn", "fullscreenZoomOut", "fullscreenNormalSize", "fullscreenBestFit",
           "fullscreenRotateLeft", "fullscreenRotateRight", "fullscreenPause", "fullscreenLeave" })
        QVERIFY2(button(name) && button(name)->isVisible(), name);
    QVERIFY(button("fullscreenLeave")->x() + button("fullscreenLeave")->width()
            > toolbar->width() - 20);
    button("fullscreenNext")->click();
    QTRY_COMPARE(shownName(), QString("b.png"));
    button("fullscreenLast")->click();
    QTRY_COMPARE(shownName(), QString("c.png"));
    button("fullscreenFirst")->click();
    QTRY_COMPARE(shownName(), QString("a.png"));
    QTRY_VERIFY(button("fullscreenBestFit")->isChecked());
    button("fullscreenZoomIn")->click();
    QVERIFY(!windowView->isFitted());
    QVERIFY(!button("fullscreenBestFit")->isChecked());
    button("fullscreenBestFit")->click();
    QVERIFY(windowView->isFitted());
    QVERIFY(button("fullscreenBestFit")->isChecked());
    // Pause is pressed while no slideshow runs.
    QVERIFY(button("fullscreenPause")->isChecked());
    button("fullscreenPause")->click();
    QVERIFY(!button("fullscreenPause")->isChecked());
    button("fullscreenPause")->click();
    QVERIFY(button("fullscreenPause")->isChecked());

    // The pointer on the toolbar keeps it.
    QEvent enter(QEvent::Enter);
    QApplication::sendEvent(toolbar, &enter);
    QVERIFY(!hideTimer->isActive());
    QTest::qWait(2300);
    QVERIFY(toolbar->isVisible());
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(toolbar, &leave);
    QVERIFY(hideTimer->isActive());

    // Moves lower down keep it; 2 s after the last one it goes, and the pointer with it.
    movePointer(windowView, QPoint(300, 300));
    QTest::qWait(1500);
    movePointer(windowView, QPoint(310, 300));
    QTest::qWait(1000);
    QVERIFY(toolbar->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!toolbar->isVisible(), 3000);
    QCOMPARE(windowView->viewport()->cursor().shape(), Qt::BlankCursor);
    movePointer(windowView, QPoint(320, 300));
    QCOMPARE(windowView->viewport()->cursor().shape(), Qt::ArrowCursor);
    QVERIFY(!toolbar->isVisible());

    // Leave Fullscreen.
    movePointer(windowView, QPoint(300, 0));
    QTRY_VERIFY(toolbar->isVisible());
    button("fullscreenLeave")->click();
    QTRY_VERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QVERIFY(!toolbar->isVisible());
    QCOMPARE(windowView->viewport()->cursor().shape(), Qt::ArrowCursor);
    QVERIFY(!hideTimer->isActive());
}

void ViewBehaviourTests::sidePaneLikeEog()
{
    // eog's side pane with its Properties page: at the right of the image, toggled with F9 or
    // Show > Side Pane, for every window, never in fullscreen.
    QCOMPARE(QVSidePane::formatFileSize(0), QString("0 bytes"));
    QCOMPARE(QVSidePane::formatFileSize(1), QString("1 byte"));
    QCOMPARE(QVSidePane::formatFileSize(999), QString("999 bytes"));
    QCOMPARE(QVSidePane::formatFileSize(1000), QString("1.0 kB"));
    QCOMPARE(QVSidePane::formatFileSize(1234567), QString("1.2 MB"));
    QCOMPARE(QVSidePane::formatImageSize(QSize(300, 200)), QString::fromUtf8("300 × 200 pixels"));

    QTemporaryDir own;
    QVERIFY(own.isValid());
    QDir(own.path()).mkdir("Holiday");
    const QString path = own.filePath("Holiday/beach.png");
    {
        QImage image(300, 200, QImage::Format_RGB32);
        image.fill(Qt::darkGreen);
        QVERIFY(image.save(path));
    }
    QSettings().remove("sidepane");
    const auto restore = qScopeGuard([]() { QSettings().remove("sidepane"); });
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    QVGraphicsView *windowView = openInActiveWindow(window, path);
    QVERIFY(windowView);
    auto *pane = window.findChild<QVSidePane *>("sidePane");
    QVERIFY(pane);
    QVERIFY(!pane->isVisible());

    // The ⋮ menu's Show > Side Pane, checkable, with F9.
    auto *showMenu = window.findChild<QMenu *>("showMenu");
    QVERIFY(showMenu);
    QCOMPARE(showMenu->actions().size(), 1);
    QAction *menuAction = showMenu->actions().first();
    QCOMPARE(menuAction->text(), QString("S&ide Pane"));
    QVERIFY(menuAction->shortcuts().contains(QKeySequence(Qt::Key_F9)));
    QVERIFY(!menuAction->isChecked());

    windowView->setZoomLevel(3.0);
    QTest::keyClick(windowView, Qt::Key_F9);
    QTRY_VERIFY(pane->isVisible());
    QVERIFY(menuAction->isChecked());
    QCOMPARE(QSettings().value("sidepane").toBool(), true);
    // Opening it leaves the zoom alone.
    QCOMPARE(windowView->getZoomLevel(), 3.0);
    // At the right of the image, 210 px wide, with its own background.
    QCOMPARE(pane->width(), 210);
    QVERIFY(pane->geometry().left() >= windowView->geometry().right());
    QCOMPARE(pane->geometry().right(), window.centralWidget()->width() - 1);
    QVERIFY(pane->autoFillBackground());
    // The overlay buttons stay over the image.
    auto *next = window.findChild<QToolButton *>("overlayNext");
    QVERIFY(next->geometry().right() < windowView->width());

    const auto value = [pane](int row) {
        return pane->findChild<QLabel *>("sidePaneValue" + QString::number(row))->text();
    };
    QCOMPARE(value(0), QString::fromUtf8("300 × 200 pixels"));
    QCOMPARE(value(1), QMimeDatabase().mimeTypeForName("image/png").comment());
    QCOMPARE(value(2), QVSidePane::formatFileSize(QFileInfo(path).size()));
    QVERIFY(value(3).contains(">Holiday</a>"));
    // No metadata in this file: no Show Details.
    QVERIFY(!pane->findChild<QPushButton *>("sidePaneShowDetails")->isVisible());

    // Not in fullscreen; back after.
    window.toggleFullScreen();
    QTRY_VERIFY(window.windowState().testFlag(Qt::WindowFullScreen));
    QVERIFY(!pane->isVisible());
    window.toggleFullScreen();
    QTRY_VERIFY(!window.windowState().testFlag(Qt::WindowFullScreen));
    QTRY_VERIFY(pane->isVisible());

    // Its close button hides it, for good.
    pane->findChild<QToolButton *>("sidePaneClose")->click();
    QVERIFY(!pane->isVisible());
    QVERIFY(!menuAction->isChecked());
    QCOMPARE(QSettings().value("sidepane").toBool(), false);
    QCOMPARE(windowView->getZoomLevel(), 3.0);
}

void ViewBehaviourTests::sidePaneExifLikeEog()
{
    // The camera rows, from a JPEG's EXIF data, in the text libexif and eog give (checked with
    // the exif tool): APP1 segments made by hand in both byte orders, with Model, ExposureTime
    // 1/100, FNumber 28/10, ISO 200, DateTimeOriginal, MeteringMode 5, FocalLength 50/1 and
    // FocalLengthIn35mmFilm 75.
    const QByteArray segments[] = {
        QByteArray::fromHex("ffe100c045786966000049492a00080000000200100102000c00000026000000698704"
                            "00010000003200000000000000"
                            "546573742043616d6572610007009a820500010000008c0000009d8205000100000094"
                            "0000002788030001000000c800"
                            "000003900200140000009c0000000792030001000000050000000a92050001000000b0"
                            "00000005a40300010000004b00"
                            "00000000000001000000640000001c0000000a000000323032343a30363a3135203134"
                            "3a33303a303500320000000100"
                            "0000"),
        QByteArray::fromHex("ffe100c04578696600004d4d002a000000080002011000020000000c00000026876900"
                            "04000000010000003200000000"
                            "546573742043616d657261000007829a0005000000010000008c829d00050000000100"
                            "000094882700030000000100c8"
                            "000090030002000000140000009c920700030000000100050000920a00050000000100"
                            "0000b0a405000300000001004b"
                            "00000000000000000001000000640000001c0000000a323032343a30363a3135203134"
                            "3a33303a303500000000320000"
                            "0001"),
    };
    QByteArray jpeg;
    {
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        QImage image(40, 30, QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        QVERIFY(image.save(&buffer, "JPG"));
    }
    for (const QByteArray &segment : segments) {
        const QByteArray withExif = jpeg.left(2) + segment + jpeg.mid(2);
        const QVExif exif = QVExif::fromJpeg(withExif);
        QVERIFY(exif.found);
        QCOMPARE(exif.camera, QString("Test Camera"));
        QCOMPARE(exif.aperture, QString("f/2.8"));
        QCOMPARE(exif.exposure, QString("1/100 sec."));
        QCOMPARE(exif.iso, QString("200"));
        QCOMPARE(exif.metering, QString("Pattern"));
        QCOMPARE(exif.focalLength, QString("75.0 (35mm film), 50.0 (lens)"));
        QCOMPARE(exif.taken, QDateTime(QDate(2024, 6, 15), QTime(14, 30, 5)));

        // Cut short anywhere, it never reads past the end.
        for (int length = 0; length < withExif.size(); ++length)
            QVExif::fromJpeg(withExif.left(length));
    }
    QVERIFY(!QVExif::fromJpeg(jpeg).found);

    // Exposure times as libexif writes them.
    const auto exposure = [](quint32 numerator, quint32 denominator) {
        QByteArray tiff("II*\0\x08\0\0\0", 8);
        const auto le16 = [&tiff](quint16 v) { tiff += char(v & 0xff), tiff += char(v >> 8); };
        const auto le32 = [&](quint32 v) {
            le16(v & 0xffff);
            le16(v >> 16);
        };
        // IFD0: an Exif pointer to the sub-IFD at 26; the sub-IFD: ExposureTime, at 44.
        le16(1), le16(0x8769), le16(4), le32(1), le32(26), le32(0);
        le16(1), le16(0x829a), le16(5), le32(1), le32(44), le32(0);
        le32(numerator), le32(denominator);
        return QVExif::fromTiff(tiff).exposure;
    };
    QCOMPARE(exposure(1, 3), QString("1/3 sec."));
    QCOMPARE(exposure(10, 25), QString("1/2 sec."));
    QCOMPARE(exposure(13, 10), QString("1 sec."));
    QCOMPARE(exposure(30, 1), QString("30 sec."));
    QCOMPARE(exposure(1, 0), QString());

    // An Exif pointer back to IFD0 is read once, and reads no camera values.
    {
        QByteArray tiff("II*\0\x08\0\0\0", 8);
        tiff += QByteArray::fromHex("0100698704000100000008000000") + QByteArray(4, 0);
        const QVExif exif = QVExif::fromTiff(tiff);
        QVERIFY(exif.found);
        QVERIFY(exif.aperture.isEmpty());
    }
    // An entry count past the end gives nothing, and no crash.
    QVERIFY(QVExif::fromTiff(QByteArray("MM\0*\0\0\0\x08\xff\xff", 10)).camera.isEmpty());

    // In the pane: the rows, and Show Details.
    QTemporaryDir own;
    QVERIFY(own.isValid());
    const QString path = own.filePath("camera.jpg");
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(jpeg.left(2) + segments[1] + jpeg.mid(2));
    }
    QSettings().setValue("sidepane", true);
    const auto restore = qScopeGuard([]() { QSettings().remove("sidepane"); });
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    QVGraphicsView *windowView = openInActiveWindow(window, path);
    QVERIFY(windowView);
    auto *pane = window.findChild<QVSidePane *>("sidePane");
    QTRY_VERIFY(pane->isVisible());
    const auto value = [pane](int row) {
        return pane->findChild<QLabel *>("sidePaneValue" + QString::number(row))->text();
    };
    QTRY_COMPARE(value(4), QString("f/2.8"));
    QCOMPARE(value(5), QString("1/100 sec."));
    QCOMPARE(value(6), QString("75.0 (35mm film), 50.0 (lens)"));
    QCOMPARE(value(7), QString("200"));
    QCOMPARE(value(8), QString("Pattern"));
    QCOMPARE(value(9), QString("Test Camera"));
    QCOMPARE(value(10), QLocale().toString(QDate(2024, 6, 15), "ddd, dd MMMM yyyy"));
    QCOMPARE(value(11), QString("14:30:05"));
    QVERIFY(pane->findChild<QPushButton *>("sidePaneShowDetails")->isVisible());
}

void ViewBehaviourTests::contextMenuLikeEog()
{
    // eog's view-popup-menu: Open With | Copy | Move to Trash | Properties, Show Containing
    // Folder. (Save, Save As, Print and Set as Wallpaper: qView has no such actions.)
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    const auto closeWindow = qScopeGuard([&window]() { window.close(); });
    auto *menu = window.findChild<QMenu *>("contextMenu");
    QVERIFY(menu);
    QStringList entries;
    for (QAction *action : menu->actions()) {
        if (action->isSeparator())
            entries << "|";
        else if (action->menu())
            entries << action->menu()->menuAction()->data().toString();
        else
            entries << action->data().toStringList().value(0);
    }
    QCOMPARE(entries,
             QStringList({ "openwith", "|", "copy", "|", "delete", "|", "properties",
                           "opencontainingfolder" }));
    QCOMPARE(menu->actions().constLast()->text(), QString("Show Containing &Folder"));
}

void ViewBehaviourTests::zoomBarHostedDecoration()
{
#ifndef QV_TEST_DECORATION_MODULE
    QSKIP("The window decoration module isn't built (needs KDecoration3 and KF6CoreAddons)");
#else
    // The module beside the test, where the bar looks for it; gone again afterwards, so other
    // tests keep the bar's own buttons.
    const QString module =
            QDir(QCoreApplication::applicationDirPath()).filePath("qteog-kdecoration.so");
    QFile::remove(module);
    QVERIFY(QFile::copy(QV_TEST_DECORATION_MODULE, module));
    const auto removeModule = qScopeGuard([module]() { QFile::remove(module); });

    // A small Aurorae SVG theme: a dark title strip, and buttons that are green at rest, red
    // under the pointer, blue while pressed.
    const QDir themes(QDir(qEnvironmentVariable("XDG_DATA_HOME")).filePath("aurorae/themes"));
    QVERIFY(themes.mkpath("QvTest"));
    const auto removeTheme =
            qScopeGuard([themes]() { QDir(themes.filePath("QvTest")).removeRecursively(); });
    const auto write = [&themes](const QString &name, const QByteArray &text) {
        QFile file(themes.filePath("QvTest/" + name));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(text);
    };
    QByteArray decoration = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"30\" height=\"30\">";
    const QList<QPair<QByteArray, QByteArray>> parts = {
        { "topleft", "0,0" },     { "top", "10,0" },     { "topright", "20,0" },
        { "left", "0,10" },       { "center", "10,10" }, { "right", "20,10" },
        { "bottomleft", "0,20" }, { "bottom", "10,20" }, { "bottomright", "20,20" },
    };
    for (const auto &part : parts) {
        const QList<QByteArray> xy = part.second.split(',');
        decoration += "<rect id=\"decoration-" + part.first + "\" x=\"" + xy.at(0) + "\" y=\""
                + xy.at(1) + "\" width=\"10\" height=\"10\" fill=\"#102030\"/>";
    }
    decoration += "</svg>";
    write("decoration.svg", decoration);
    const QByteArray button =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"40\" height=\"30\">"
            "<rect id=\"active-center\" x=\"0\" y=\"0\" width=\"40\" height=\"30\" "
            "fill=\"#00ff00\"/>"
            "<rect id=\"hover-center\" x=\"0\" y=\"40\" width=\"40\" height=\"30\" "
            "fill=\"#ff0000\"/>"
            "<rect id=\"pressed-center\" x=\"0\" y=\"80\" width=\"40\" height=\"30\" "
            "fill=\"#0000ff\"/>"
            "</svg>";
    for (const char *name : { "minimize.svg", "maximize.svg", "restore.svg", "close.svg" })
        write(name, button);
    write("QvTestrc",
          "[General]\nActiveTextColor=255,255,255\nInactiveTextColor=200,200,200\n"
          "[Layout]\nBorderLeft=0\nBorderRight=0\nBorderBottom=0\nTitleEdgeTop=4\n"
          "TitleEdgeBottom=0\nTitleEdgeLeft=0\nTitleEdgeRight=0\nTitleHeight=44\n"
          "ButtonWidth=40\nButtonHeight=44\nButtonSpacing=0\n");
    write("metadata.desktop", "[Desktop Entry]\nName=QvTest\nX-KDE-PluginInfo-Name=qvtest\n");

    const QByteArray oldDesktop = qgetenv("XDG_CURRENT_DESKTOP");
    const QString kwinrc = QDir(qEnvironmentVariable("XDG_CONFIG_HOME")).filePath("kwinrc");
    const auto restore = qScopeGuard([&oldDesktop, kwinrc]() {
        qputenv("XDG_CURRENT_DESKTOP", oldDesktop);
        QFile::remove(kwinrc);
    });
    qputenv("XDG_CURRENT_DESKTOP", "KDE");
    {
        QFile file(kwinrc);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        // The older engine's name, as kwinrc may still have it: the theme runs on v2.
        file.write("[org.kde.kdecoration2]\nlibrary=org.kde.kwin.aurorae\n"
                   "theme=__aurorae__svg__QvTest\nButtonsOnLeft=\nButtonsOnRight=IAX\n"
                   "BorderSize=None\nBorderSizeAuto=false\n");
    }

    QVZoomBar bar(view, nullptr);
    QVERIFY(!bar.usesBreeze());
    bar.setWindowControls(true);
    QVERIFY(bar.hasHostedDecoration());
    // The decoration draws the buttons: the bar has none of its own.
    for (const char *name : { "minimizeButton", "maximizeButton", "closeButton" })
        QVERIFY2(!bar.findChild<QToolButton *>(name), name);
    bar.resize(qMax(bar.controlsMinimumWidth(), 700), 50);
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    // The bar is the strip: 44 px of title under a 4 px edge. A window sizes itself with it.
    QTRY_COMPARE(bar.height(), 48);
    QCOMPARE(bar.sizeHint().height(), 48);
    QRect right = bar.decorationButtonsRect(false);
    QVERIFY(bar.decorationButtonsRect(true).isEmpty());
    QCOMPARE(right, QRect(bar.width() - 120, 4, 120, 44));

    // Maximised, the theme's edges are its maximised ones (none here): the strip follows.
    bar.setMaximizedLook(true);
    QTRY_COMPARE(bar.height(), 44);
    QCOMPARE(bar.decorationButtonsRect(false), QRect(bar.width() - 120, 0, 120, 44));
    bar.setMaximizedLook(false);
    QTRY_COMPARE(bar.height(), 48);
    right = bar.decorationButtonsRect(false);
    QCOMPARE(right.size(), QSize(120, 44));
    QCOMPARE(right.right(), bar.width() - 1);
    // The controls keep clear of the buttons.
    QVERIFY(bar.findChild<QToolButton *>("gearButton")->geometry().right() < right.left());

    const auto pixel = [&bar](const QPoint &pos) {
        return bar.grab().toImage().pixelColor(pos * bar.devicePixelRatioF()).name();
    };
    const QPoint closeCentre(right.right() - 20, right.center().y());
    QTRY_COMPARE(pixel(closeCentre), QString("#00ff00"));
    QCOMPARE(pixel(QPoint(bar.width() / 2, 2)), QString("#102030"));
    // The title stands out on the strip.
    const QColor text = bar.titleLabel()->palette().color(QPalette::Active, QPalette::WindowText);
    QVERIFY2(text.lightness() > 160, qPrintable(text.name()));

    // Under the pointer, the button is the theme's hover one; pressing it, its pressed one;
    // releasing on it closes.
    auto *area = bar.findChild<QWidget *>("decorationButtonsRight");
    QVERIFY(area && area->isVisible());
    QSignalSpy closeSpy(&bar, &QVZoomBar::closeRequested);
    QCOMPARE(bar.childAt(closeCentre), area);
    const QPointF inArea = area->mapFrom(&bar, closeCentre);
    const QPointF global = area->mapToGlobal(inArea);
    const auto send = [area, inArea, global](QEvent::Type type, Qt::MouseButton button,
                                             Qt::MouseButtons buttons) {
        QMouseEvent event(type, inArea, global, button, buttons, Qt::NoModifier);
        return QApplication::sendEvent(area, &event) && event.isAccepted();
    };
    QEnterEvent enter(inArea, inArea, global);
    QApplication::sendEvent(area, &enter);
    QTRY_COMPARE(pixel(closeCentre), QString("#ff0000"));
    QVERIFY(send(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton));
    QTRY_COMPARE(pixel(closeCentre), QString("#0000ff"));
    QVERIFY(send(QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton));
    QTRY_COMPARE(closeSpy.count(), 1);
    // Leaving puts it back.
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(area, &leave);
    QTRY_COMPARE(pixel(closeCentre), QString("#00ff00"));
    // With no button under the pointer a press isn't the decoration's: it goes on to the bar.
    QVERIFY(!send(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton));

    // Without the system title bar's role, the bar is the ordinary bar again.
    bar.setWindowControls(false);
    QVERIFY(!bar.hasHostedDecoration());
    QCOMPARE(bar.maximumHeight(), QWIDGETSIZE_MAX);

    // A strip shorter than the bar's own controls need (a small theme, a large style): the
    // decoration is still the bar's, stretched to its height, its buttons centred in it.
    // (A theme of its own: a theme's settings are read once.)
    QVERIFY(themes.mkpath("QvShort"));
    const auto removeShort =
            qScopeGuard([themes]() { QDir(themes.filePath("QvShort")).removeRecursively(); });
    for (const char *name :
         { "decoration.svg", "minimize.svg", "maximize.svg", "restore.svg", "close.svg" })
        QVERIFY(QFile::copy(themes.filePath(QString("QvTest/") + name),
                            themes.filePath(QString("QvShort/") + name)));
    write("../QvShort/QvShortrc",
          "[General]\nActiveTextColor=255,255,255\nInactiveTextColor=200,200,200\n"
          "[Layout]\nBorderLeft=0\nBorderRight=0\nBorderBottom=0\nTitleEdgeTop=2\n"
          "TitleEdgeBottom=0\nTitleEdgeLeft=0\nTitleEdgeRight=0\nTitleHeight=14\n"
          "ButtonWidth=40\nButtonHeight=14\nButtonSpacing=0\n");
    write("../QvShort/metadata.desktop",
          "[Desktop Entry]\nName=QvShort\nX-KDE-PluginInfo-Name=qvshort\n");
    {
        QFile file(kwinrc);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[org.kde.kdecoration2]\nlibrary=org.kde.kwin.aurorae\n"
                   "theme=__aurorae__svg__QvShort\nButtonsOnLeft=\nButtonsOnRight=IAX\n"
                   "BorderSize=None\nBorderSizeAuto=false\n");
    }
    QVZoomBar shortBar(view, nullptr);
    shortBar.setWindowControls(true);
    QVERIFY(shortBar.hasHostedDecoration());
    shortBar.resize(qMax(shortBar.controlsMinimumWidth(), 700), 50);
    shortBar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&shortBar));
    // As high as the controls need: the field with room around it, and the buttons.
    QTRY_VERIFY(shortBar.height() >= shortBar.zoomField()->sizeHint().height() + 2);
    const int height = shortBar.height();
    QVERIFY(height > 16);
    QCOMPARE(shortBar.sizeHint().height(), height);
    const int offset = (height - 16) / 2;
    const QRect buttons = shortBar.decorationButtonsRect(false);
    QCOMPARE(buttons, QRect(shortBar.width() - 120, 2 + offset, 120, 14));
    const auto shortPixel = [&shortBar](const QPoint &pos) {
        return shortBar.grab().toImage().pixelColor(pos * shortBar.devicePixelRatioF()).name();
    };
    const QPoint shortClose(buttons.right() - 20, buttons.center().y());
    QTRY_COMPARE(shortPixel(shortClose), QString("#00ff00"));
    // The strip fills the bar, above and below the buttons too.
    for (const QPoint &pos :
         { QPoint(shortBar.width() / 2, 0), QPoint(shortBar.width() / 2, height - 1),
           QPoint(shortClose.x(), 0), QPoint(shortClose.x(), height - 1) })
        QVERIFY2(shortPixel(pos) == QString("#102030"), qPrintable(QString::number(pos.y())));
    // The buttons answer over the bar's whole height: its top row is on them.
    auto *shortArea = shortBar.findChild<QWidget *>("decorationButtonsRight");
    QVERIFY(shortArea);
    QCOMPARE(shortArea->geometry(), QRect(buttons.left(), 0, 120, height));
    const QPointF top(shortClose.x() - buttons.left(), 0);
    const QPointF topGlobal = shortArea->mapToGlobal(top);
    QEnterEvent shortEnter(top, top, topGlobal);
    QApplication::sendEvent(shortArea, &shortEnter);
    QTRY_COMPARE(shortPixel(shortClose), QString("#ff0000"));
    QSignalSpy shortCloseSpy(&shortBar, &QVZoomBar::closeRequested);
    QMouseEvent press(QEvent::MouseButtonPress, top, topGlobal, Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QApplication::sendEvent(shortArea, &press);
    QVERIFY(press.isAccepted());
    QTRY_COMPARE(shortPixel(shortClose), QString("#0000ff"));
    QMouseEvent release(QEvent::MouseButtonRelease, top, topGlobal, Qt::LeftButton, Qt::NoButton,
                        Qt::NoModifier);
    QApplication::sendEvent(shortArea, &release);
    QTRY_COMPARE(shortCloseSpy.count(), 1);

    // A theme with rounded corners: on a window that can be see-through, the bar gives the
    // window that radius, measured from what the decoration leaves clear (Aurorae sets none).
    QVERIFY(themes.mkpath("QvRound"));
    const auto removeRound =
            qScopeGuard([themes]() { QDir(themes.filePath("QvRound")).removeRecursively(); });
    for (const char *name : { "minimize.svg", "maximize.svg", "restore.svg", "close.svg" })
        QVERIFY(QFile::copy(themes.filePath(QString("QvTest/") + name),
                            themes.filePath(QString("QvRound/") + name)));
    QByteArray round = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"30\" height=\"30\">";
    for (const auto &part : parts) {
        const QList<QByteArray> xy = part.second.split(',');
        if (part.first == "topleft")
            // A quarter disc of radius 10, its centre at the corner's inner corner.
            round += "<path id=\"decoration-topleft\" d=\"M0,10 A10,10 0 0 1 10,0 L10,10 Z\" "
                     "fill=\"#102030\"/>";
        else
            round += "<rect id=\"decoration-" + part.first + "\" x=\"" + xy.at(0) + "\" y=\""
                    + xy.at(1) + "\" width=\"10\" height=\"10\" fill=\"#102030\"/>";
    }
    round += "</svg>";
    write("../QvRound/decoration.svg", round);
    write("../QvRound/QvRoundrc",
          "[General]\nActiveTextColor=255,255,255\nInactiveTextColor=200,200,200\n"
          "[Layout]\nBorderLeft=0\nBorderRight=0\nBorderBottom=0\nTitleEdgeTop=10\n"
          "TitleEdgeBottom=0\nTitleEdgeLeft=10\nTitleEdgeRight=10\nTitleHeight=44\n"
          "ButtonWidth=40\nButtonHeight=44\nButtonSpacing=0\n");
    write("../QvRound/metadata.desktop",
          "[Desktop Entry]\nName=QvRound\nX-KDE-PluginInfo-Name=qvround\n");
    {
        QFile file(kwinrc);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[org.kde.kdecoration2]\nlibrary=org.kde.kwin.aurorae\n"
                   "theme=__aurorae__svg__QvRound\nButtonsOnLeft=\nButtonsOnRight=IAX\n"
                   "BorderSize=None\nBorderSizeAuto=false\n");
    }
    QVZoomBar roundBar(view, nullptr);
    roundBar.setAttribute(Qt::WA_TranslucentBackground);
    roundBar.setWindowControls(true);
    QVERIFY(roundBar.hasHostedDecoration());
    const qreal radius = roundBar.decorationCornerRadius();
    QVERIFY2(qAbs(radius - 10) <= 1.5, qPrintable(QString::number(radius)));
    // Square corners: none.
    QVERIFY(shortBar.hasHostedDecoration());
    QCOMPARE(shortBar.decorationCornerRadius(), 0.0);

    // A theme for a blur behind it: the whole strip translucent, its corners no clearer than
    // the rest. That isn't a rounded corner.
    const auto makeTheme = [&](const QByteArray &name, const QByteArray &decorationSvg,
                               const QByteArray &rc) -> bool {
        if (!themes.mkpath(name))
            return false;
        for (const char *file : { "minimize.svg", "maximize.svg", "restore.svg", "close.svg" })
            if (!QFile::copy(themes.filePath(QString("QvTest/") + file),
                             themes.filePath(QString(name + "/") + file)))
                return false;
        write("../" + name + "/decoration.svg", decorationSvg);
        write("../" + name + "/" + name + "rc",
              "[General]\nActiveTextColor=255,255,255\nInactiveTextColor=200,200,200\n"
              "[Layout]\nBorderLeft=0\nBorderRight=0\nBorderBottom=0\nTitleEdgeBottom=0\n"
              "ButtonSpacing=0\n"
                      + rc);
        write("../" + name + "/metadata.desktop",
              "[Desktop Entry]\nName=" + name + "\nX-KDE-PluginInfo-Name=" + name.toLower() + "\n");
        QFile file(kwinrc);
        return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
                && file.write("[org.kde.kdecoration2]\nlibrary=org.kde.kwin.aurorae\n"
                              "theme=__aurorae__svg__"
                              + name
                              + "\nButtonsOnLeft=\nButtonsOnRight=IAX\n"
                                "BorderSize=None\nBorderSizeAuto=false\n")
                > 0;
    };
    const auto removeThemes = qScopeGuard([themes]() {
        for (const char *name : { "QvClear", "QvCorner" })
            QDir(themes.filePath(name)).removeRecursively();
    });
    QByteArray clear = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"30\" height=\"30\">";
    for (const auto &part : parts) {
        const QList<QByteArray> xy = part.second.split(',');
        clear += "<rect id=\"decoration-" + part.first + "\" x=\"" + xy.at(0) + "\" y=\"" + xy.at(1)
                + "\" width=\"10\" height=\"10\" fill=\"#102030\" "
                  "fill-opacity=\"0.8\"/>";
    }
    clear += "</svg>";
    QVERIFY(makeTheme("QvClear", clear,
                      "TitleEdgeTop=4\nTitleEdgeLeft=0\nTitleEdgeRight=0\nTitleHeight=44\n"
                      "ButtonWidth=40\nButtonHeight=44\n"));
    QVZoomBar clearBar(view, nullptr);
    clearBar.setAttribute(Qt::WA_TranslucentBackground);
    clearBar.setWindowControls(true);
    QVERIFY(clearBar.hasHostedDecoration());
    QCOMPARE(clearBar.decorationCornerRadius(), 0.0);

    // Rounded corners on a strip shorter than the bar, its close button reaching the right
    // edge: the button is drawn whole where it is centred, its top right too, hovered or not
    // (the strip's own corner art stays at the top, out of the button).
    QByteArray corner = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"30\" height=\"30\">";
    for (const auto &part : parts) {
        const QList<QByteArray> xy = part.second.split(',');
        if (part.first == "topleft")
            corner += "<path id=\"decoration-topleft\" d=\"M0,10 A10,10 0 0 1 10,0 L10,10 Z\" "
                      "fill=\"#102030\"/>";
        else if (part.first == "topright")
            corner += "<path id=\"decoration-topright\" d=\"M20,0 A10,10 0 0 1 30,10 L20,10 Z\" "
                      "fill=\"#102030\"/>";
        else
            corner += "<rect id=\"decoration-" + part.first + "\" x=\"" + xy.at(0) + "\" y=\""
                    + xy.at(1) + "\" width=\"10\" height=\"10\" fill=\"#102030\"/>";
    }
    corner += "</svg>";
    QVERIFY(makeTheme("QvCorner", corner,
                      "TitleEdgeTop=0\nTitleEdgeLeft=0\nTitleEdgeRight=0\nTitleHeight=16\n"
                      "ButtonWidth=40\nButtonHeight=16\n"));
    // Its close button with a mark in its own top right corner, as a rounded button has art
    // there that the rows below it don't repeat.
    const QByteArray marked =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"40\" height=\"30\">"
            "<g id=\"active-center\"><rect x=\"0\" y=\"0\" width=\"40\" height=\"30\" "
            "fill=\"#00ff00\"/><rect x=\"36\" y=\"0\" width=\"4\" height=\"4\" "
            "fill=\"#ffff00\"/></g>"
            "<g id=\"hover-center\"><rect x=\"0\" y=\"40\" width=\"40\" height=\"30\" "
            "fill=\"#ff0000\"/><rect x=\"36\" y=\"40\" width=\"4\" height=\"4\" "
            "fill=\"#ff00ff\"/></g>"
            "</svg>";
    QVERIFY(QFile::remove(themes.filePath("QvCorner/close.svg")));
    write("../QvCorner/close.svg", marked);
    QVZoomBar cornerBar(view, nullptr);
    cornerBar.setAttribute(Qt::WA_TranslucentBackground);
    cornerBar.setWindowControls(true);
    QVERIFY(cornerBar.hasHostedDecoration());
    QVERIFY(cornerBar.decorationCornerRadius() > 5);
    cornerBar.resize(qMax(cornerBar.controlsMinimumWidth(), 700), 50);
    cornerBar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&cornerBar));
    QTRY_VERIFY(cornerBar.height() > 16);
    const QRect cornerButtons = cornerBar.decorationButtonsRect(false);
    QCOMPARE(cornerButtons.right(), cornerBar.width() - 1);
    QVERIFY(cornerButtons.top() > 0);
    const auto cornerPixel = [&cornerBar](const QPoint &pos) {
        return cornerBar.grab().toImage().pixelColor(pos * cornerBar.devicePixelRatioF()).name();
    };
    // The button's top right corner, where the window's corner would be at the strip's top.
    const QPoint edge(cornerButtons.right() - 1, cornerButtons.top() + 1);
    QTRY_COMPARE(cornerPixel(edge), QString("#ffff00"));
    auto *cornerArea = cornerBar.findChild<QWidget *>("decorationButtonsRight");
    QVERIFY(cornerArea);
    const QPointF inCorner = cornerArea->mapFrom(&cornerBar, edge);
    QEnterEvent cornerEnter(inCorner, inCorner, cornerArea->mapToGlobal(inCorner));
    QApplication::sendEvent(cornerArea, &cornerEnter);
    QTRY_COMPARE(cornerPixel(edge), QString("#ff00ff"));
    QCOMPARE(cornerPixel(QPoint(cornerButtons.right() - 20, cornerButtons.center().y())),
             QString("#ff0000"));
    // Beside the group, above it, the strip.
    QCOMPARE(cornerPixel(QPoint(cornerButtons.left() - 2, 0)), QString("#102030"));
#endif
}

int main(int argc, char *argv[])
{
    // Fresh settings for every run, so saved user or test state (window state, options)
    // cannot change the results.
    QTemporaryDir configDir;
    qputenv("XDG_CONFIG_HOME", configDir.path().toLocal8Bit());
    // One known PNG viewer for the Open With menus, whatever apps this machine has.
    QTemporaryDir dataDir;
    QDir(dataDir.path()).mkpath("applications");
    QFile viewer(dataDir.filePath("applications/qeog-test-viewer.desktop"));
    if (!viewer.open(QIODevice::WriteOnly))
        return 1;
    viewer.write("[Desktop Entry]\nType=Application\nName=" + fakeViewerName.toUtf8()
                 + "\nExec=true %f\nMimeType=image/png;\n");
    viewer.close();
    qputenv("XDG_DATA_HOME", dataDir.path().toLocal8Bit());
    QVApplication app(argc, argv);
    ViewBehaviourTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "tst_viewbehaviour.moc"
