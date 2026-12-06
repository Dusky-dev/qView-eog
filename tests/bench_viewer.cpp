// Performance bench for the image view.
//
// Uses only QVGraphicsView API that exists in upstream qView, so the same file can be
// built against the unmodified viewer and against this fork for before/after numbers.
// Run in Release, with QT_QPA_PLATFORM=offscreen or under xvfb. Offscreen timings are
// only meaningful as a comparison between builds on the same machine.

#include <QtTest>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>
#include <algorithm>

#include "qvapplication.h"
#include "qvgraphicsview.h"
#include "qvzoombar.h"
#include "mainwindow.h"

namespace {

qint64 peakRssKb()
{
    QFile status("/proc/self/status");
    if (!status.open(QIODevice::ReadOnly))
        return -1;
    const QList<QByteArray> lines = status.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("VmHWM:"))
            return line.mid(6).trimmed().split(' ').first().toLongLong();
    }
    return -1;
}

double median(QVector<double> values)
{
    if (values.isEmpty())
        return 0;
    std::sort(values.begin(), values.end());
    return values.at(values.size() / 2);
}

void writeTestImage(const QString &path, const QSize &size, int seed, const char *format)
{
    QImage image(size, QImage::Format_RGB32);
    image.fill(QColor::fromHsv((seed * 37) % 360, 160, 200));
    QPainter painter(&image);
    for (int i = 0; i < 40; i++) {
        painter.setPen(QPen(QColor::fromHsv((seed * 37 + i * 9) % 360, 220, 120), 9));
        painter.drawLine(0, i * size.height() / 40, size.width(),
                         size.height() - i * size.height() / 40);
    }
    painter.end();
    QVERIFY(image.save(path, format, 90));
}

} // namespace

class ViewerBench : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void benchFolderNavigation();
    void benchZoomSteps();
    void benchZoomStepsWithBar();
    void benchLargeImage();
    void benchPanInWindow();
    void benchPanTransparentInWindow();
    void cleanupTestCase();

private:
    bool loadAndWait(const QString &path, double *elapsedMs);
    void report(const QString &name, double value, const QString &unit);
    void panInWindow(const QString &path, const char *name);

    QTemporaryDir dir;
    QVGraphicsView *view = nullptr;
    QStringList folderFiles;
    QString largeFile;
};

void ViewerBench::report(const QString &name, double value, const QString &unit)
{
    // One machine-readable line per number, for scripts that compare runs.
    qInfo().noquote() << QString("BENCH %1 %2 %3").arg(name).arg(value, 0, 'f', 2).arg(unit);
}

bool ViewerBench::loadAndWait(const QString &path, double *elapsedMs)
{
    QSignalSpy spy(view, &QVGraphicsView::fileChanged);
    QElapsedTimer timer;
    timer.start();
    view->loadFile(path);
    if (spy.isEmpty() && !spy.wait(30000))
        return false;
    view->viewport()->repaint();
    *elapsedMs = timer.nsecsElapsed() / 1e6;
    return true;
}

void ViewerBench::initTestCase()
{
    QVERIFY(dir.isValid());
    QDir(dir.path()).mkdir("folder");
    for (int i = 0; i < 12; i++) {
        const QString path = dir.filePath(QString("folder/img%1.jpg").arg(i, 2, 10, QChar('0')));
        writeTestImage(path, QSize(4000, 3000), i, "JPG");
        folderFiles << path;
    }
    largeFile = dir.filePath("large.png");
    writeTestImage(largeFile, QSize(12000, 9000), 99, "PNG");

    view = new QVGraphicsView();
    view->resize(1280, 800);
    view->show();
    QVERIFY(QTest::qWaitForWindowExposed(view));
}

void ViewerBench::benchFolderNavigation()
{
    double firstLoad = 0;
    QVERIFY(loadAndWait(folderFiles.first(), &firstLoad));
    report("first_load_4000x3000_jpg", firstLoad, "ms");

    // Let neighbour preloading finish so "next" measures the cached path.
    QTest::qWait(1500);

    QVector<double> nextTimes;
    for (int i = 1; i < folderFiles.size(); i++) {
        double elapsed = 0;
        QSignalSpy spy(view, &QVGraphicsView::fileChanged);
        QElapsedTimer timer;
        timer.start();
        view->goToFile(QVGraphicsView::GoToFileMode::next);
        QVERIFY(!spy.isEmpty() || spy.wait(30000));
        view->viewport()->repaint();
        elapsed = timer.nsecsElapsed() / 1e6;
        nextTimes << elapsed;
        // Pause like a person looking at each image, so the preload can keep up.
        QTest::qWait(400);
    }
    report("next_paced_median", median(nextTimes), "ms");

    QVector<double> rapidTimes;
    for (int i = 0; i < folderFiles.size() - 1; i++) {
        QSignalSpy spy(view, &QVGraphicsView::fileChanged);
        QElapsedTimer timer;
        timer.start();
        view->goToFile(QVGraphicsView::GoToFileMode::previous);
        QVERIFY(!spy.isEmpty() || spy.wait(30000));
        view->viewport()->repaint();
        rapidTimes << timer.nsecsElapsed() / 1e6;
    }
    report("previous_rapid_median", median(rapidTimes), "ms");
}

void ViewerBench::benchZoomSteps()
{
    double elapsed = 0;
    QVERIFY(loadAndWait(folderFiles.first(), &elapsed));
    QTest::qWait(200);

    const QPoint centre = view->viewport()->rect().center();
    QVector<double> stepTimes;
    // In and back out, so the run covers both small and large on-screen sizes.
    for (int i = 0; i < 40; i++) {
        QElapsedTimer timer;
        timer.start();
        if (i < 20)
            view->zoomIn(centre);
        else
            view->zoomOut(centre);
        view->viewport()->repaint();
        stepTimes << timer.nsecsElapsed() / 1e6;
    }
    report("zoom_step_repaint_median", median(stepTimes), "ms");
    report("zoom_step_repaint_max", *std::max_element(stepTimes.begin(), stepTimes.end()), "ms");

    // Time until the delayed smooth rescale has been applied and painted.
    QElapsedTimer settle;
    settle.start();
    view->zoomIn(centre);
    QTest::qWait(60);
    view->viewport()->repaint();
    report("zoom_settle_incl_50ms_timer", settle.nsecsElapsed() / 1e6, "ms");
}

// The same steps with the slim bar following the zoom (its field is updated and repainted on
// every step), to compare with zoom_step_repaint_median.
void ViewerBench::benchZoomStepsWithBar()
{
    double elapsed = 0;
    QVERIFY(loadAndWait(folderFiles.first(), &elapsed));
    QVZoomBar bar(view, nullptr);
    bar.show();
    QTest::qWait(200);

    const QPoint centre = view->viewport()->rect().center();
    QVector<double> stepTimes;
    for (int i = 0; i < 40; i++) {
        QElapsedTimer timer;
        timer.start();
        if (i < 20)
            view->zoomIn(centre);
        else
            view->zoomOut(centre);
        view->viewport()->repaint();
        bar.repaint();
        stepTimes << timer.nsecsElapsed() / 1e6;
    }
    report("zoom_step_with_bar_median", median(stepTimes), "ms");
}

void ViewerBench::benchLargeImage()
{
    double elapsed = 0;
    QVERIFY(loadAndWait(largeFile, &elapsed));
    report("load_12000x9000_png", elapsed, "ms");
    QTest::qWait(200);

    const QPoint centre = view->viewport()->rect().center();

    // Zoom to twice the fit and wait for the delayed smooth rescale (50 ms timer) to be
    // applied and painted: the expensive path, which runs after every burst of steps.
    QVector<double> settleTimes;
    for (int i = 0; i < 5; i++) {
        view->resetScale();
        QTest::qWait(150);
        QElapsedTimer timer;
        timer.start();
        view->zoom(2.0, centre);
        QTest::qWait(60);
        view->viewport()->repaint();
        settleTimes << timer.nsecsElapsed() / 1e6;
    }
    report("large_zoom_2x_fit_settle_incl_50ms_timer", median(settleTimes), "ms");

    QVector<double> stepTimes;
    for (int i = 0; i < 30; i++) {
        QElapsedTimer timer;
        timer.start();
        view->zoomIn(centre);
        view->viewport()->repaint();
        stepTimes << timer.nsecsElapsed() / 1e6;
    }
    QTest::qWait(200);
    report("large_zoom_step_repaint_median", median(stepTimes), "ms");
    report("peak_rss", peakRssKb() / 1024.0, "MiB");
}

// A left-drag pan in a whole window (bar, frame and the overlay buttons, which pointer moves
// reveal), each move painted before the next.
void ViewerBench::benchPanInWindow()
{
    panInWindow(folderFiles.first(), "pan_move_in_window_median");
}

void ViewerBench::benchPanTransparentInWindow()
{
    // The check pattern is drawn behind images with an alpha channel.
    const QString path = dir.filePath("transparent.png");
    QImage image(4000, 3000, QImage::Format_ARGB32);
    image.fill(QColor(200, 40, 40, 120));
    QVERIFY(image.save(path));
    panInWindow(path, "pan_move_transparent_in_window_median");
}

void ViewerBench::panInWindow(const QString &path, const char *name)
{
    MainWindow window;
    window.setAttribute(Qt::WA_DeleteOnClose, false);
    window.resize(1280, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *windowView = window.findChild<QVGraphicsView *>();
    QSignalSpy spy(windowView, &QVGraphicsView::fileChanged);
    window.openFile(path);
    QVERIFY(!spy.isEmpty() || spy.wait(30000));
    windowView->setZoomLevel(1.0);
    QTest::qWait(200);

    QWidget *viewport = windowView->viewport();
    QPoint pos = viewport->rect().center();
    const auto send = [viewport](QEvent::Type type, const QPoint &at, Qt::MouseButton button,
                                 Qt::MouseButtons buttons) {
        QMouseEvent event(type, QPointF(at), QPointF(viewport->mapToGlobal(at)), button, buttons,
                          Qt::NoModifier);
        QApplication::sendEvent(viewport, &event);
    };
    send(QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
    QVector<double> moveTimes;
    for (int i = 0; i < 200; i++) {
        pos += QPoint(i < 100 ? -3 : 3, i < 100 ? -2 : 2);
        QElapsedTimer timer;
        timer.start();
        send(QEvent::MouseMove, pos, Qt::NoButton, Qt::LeftButton);
        window.repaint();
        moveTimes << timer.nsecsElapsed() / 1e6;
    }
    send(QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
    report(name, median(moveTimes), "ms");
    window.close();
}

void ViewerBench::cleanupTestCase()
{
    delete view;
}

int main(int argc, char *argv[])
{
    // Fresh settings for every run, so saved user or test state (window state, options)
    // cannot change the results.
    QTemporaryDir configDir;
    qputenv("XDG_CONFIG_HOME", configDir.path().toLocal8Bit());
    QVApplication app(argc, argv);
    ViewerBench bench;
    return QTest::qExec(&bench, argc, argv);
}

#include "bench_viewer.moc"
