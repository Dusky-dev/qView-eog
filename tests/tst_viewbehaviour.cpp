// Behaviour of the image view that is meant to match Eye of GNOME.
#include <QtTest>
#include <QGraphicsPixmapItem>
#include <QImage>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QWheelEvent>

#include "qvapplication.h"
#include "qvgraphicsview.h"
#include "mainwindow.h"
#include <QDrag>
#include <QSettings>
#include "settingsmanager.h"
#include "zoommath.h"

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
    void mainWindowDoubleClickAndMiddleButton();
    void migratesOnlyUpstreamDefaults();
    void noDuplicateDefaultShortcuts();
    void rotatedImageStaysFitted();
    void mirroredAndFlippedZoomKeepsAnchor();
    void animatedGifFitsAndZooms();
    void svgFitsAndZooms();
    void fullscreenEnlargesSmallImage();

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
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 0.95 * view->viewport()->width() / 4000.0));
    // A small gap on the limiting side (left and right), centred.
    const QRectF rect = imageRectInViewport();
    const qreal gap = view->viewport()->width() * 0.025;
    QVERIFY2(qAbs(rect.left() - gap) <= 1.0
                     && qAbs(view->viewport()->width() - rect.right() - gap) <= 1.0,
             qPrintable(QString("left %1 right %2").arg(rect.left()).arg(rect.right())));
    // Zooming in can fill the window edge to edge (two 5% steps pass 100% of the width).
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
static bool dragFrom(QWidget *viewport, QStringList *urls, bool *hasImage)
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
    QVERIFY(dragFrom(view->viewport(), &urls, &hasImage));
    QCOMPARE(urls, QStringList{ QFileInfo(largePath).absoluteFilePath() });
    QVERIFY(!hasImage);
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
    // Through the real window: window sized to the image, border visible, image centred.
    QString mediumPath = dir.filePath("medium.png");
    QImage medium(600, 400, QImage::Format_RGB32);
    medium.fill(Qt::white);
    QVERIFY(medium.save(mediumPath));

    for (const QString &path : { mediumPath, largePath }) {
        MainWindow window;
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
                          << "viewport" << windowView->viewport()->size();

        QVERIFY(windowView->isFitted());
        const QRectF rect =
                windowView->viewportTransform().mapRect(windowView->scene()->itemsBoundingRect());
        const QRectF viewport = windowView->viewport()->rect();
        // A visible border on every side, and centred.
        QVERIFY(rect.left() >= 1 && rect.top() >= 1 && rect.right() <= viewport.right() - 1
                && rect.bottom() <= viewport.bottom() - 1);
        QVERIFY(qAbs(rect.center().x() - viewport.center().x()) <= 1.0);
        window.close();
    }
}

void ViewBehaviourTests::mainWindowDoubleClickAndMiddleButton()
{
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *windowView = window.findChild<QVGraphicsView *>();
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(largePath);
    QVERIFY(!spy.isEmpty() || spy.wait(10000));

    // Middle button still resets the zoom (qView behaviour; eog pans instead).
    windowView->setZoomLevel(1.0);
    QTest::mousePress(windowView->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(100, 100));
    QTest::mouseRelease(windowView->viewport(), Qt::MiddleButton, Qt::NoModifier, QPoint(100, 100));
    QVERIFY(windowView->isFitted());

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
    }
    SettingsManager::migrateFromUpstreamDefaults();
    {
        QSettings settings;
        QVERIFY(!settings.contains("options/scalefactor"));
        QVERIFY(!settings.contains("options/pastactualsizeenabled"));
        QVERIFY(settings.contains("options/cursorzoom"));
        QVERIFY(!settings.contains("shortcuts/zoomin"));
        QCOMPARE(settings.value("shortcuts/zoomout").toStringList(), QStringList{ "Z" });

        // Runs once: a value set afterwards is left alone.
        settings.setValue("options/scalefactor", 25);
    }
    SettingsManager::migrateFromUpstreamDefaults();
    QCOMPARE(QSettings().value("options/scalefactor").toInt(), 25);
    QSettings().remove("options/scalefactor");
    QSettings().remove("shortcuts/zoomout");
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
    QVERIFY(qvApp->getActionManager()
                    .getAction("actualsize")
                    ->shortcuts()
                    .contains(QKeySequence(Qt::Key_1)));
}

// Fitted, inside the viewport with a border, and centred.
static void verifyFittedAndCentred(QVGraphicsView *view)
{
    QVERIFY(view->isFitted());
    const QRectF rect = view->viewportTransform().mapRect(view->scene()->itemsBoundingRect());
    const QRectF viewport = view->viewport()->rect();
    QVERIFY2(rect.left() >= 0.5 && rect.top() >= 0.5 && rect.right() <= viewport.right() + 0.5
                     && rect.bottom() <= viewport.bottom() + 0.5,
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
    QVERIFY(qFuzzyCompare(view->getZoomLevel(), 0.95 * view->viewport()->height() / 4000.0));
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
    window.close();
}

int main(int argc, char *argv[])
{
    // Fresh settings for every run, so saved user or test state (window state, options)
    // cannot change the results.
    QTemporaryDir configDir;
    qputenv("XDG_CONFIG_HOME", configDir.path().toLocal8Bit());
    QVApplication app(argc, argv);
    ViewBehaviourTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "tst_viewbehaviour.moc"
