#include "qvgraphicsview.h"
#include "qvapplication.h"
#include "qvinfodialog.h"
#include "qvcocoafunctions.h"
#include "settingsmanager.h"
#include "zoommath.h"
#include <QRandomGenerator>
#include <QWheelEvent>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QSettings>
#include <QMessageBox>
#include <QMovie>
#include <QtMath>
#include <QGestureEvent>
#include <QScrollBar>
#include <QDrag>
#include <QApplication>

QVGraphicsView::QVGraphicsView(QWidget *parent) : QGraphicsView(parent)
{
    // GraphicsView setup
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setFrameShape(QFrame::NoFrame);
    setTransformationAnchor(QGraphicsView::NoAnchor);
    viewport()->setAutoFillBackground(false);

    // part of a pathetic attempt at gesture support
    grabGesture(Qt::PinchGesture);

    // Scene setup
    auto *scene = new QGraphicsScene(-1000000.0, -1000000.0, 2000000.0, 2000000.0, this);
    setScene(scene);

    // Initialize other variables
    scaledSize = QSize();
    isOriginalSize = false;
    fitted = true;
    fitZoomLevel = 1.0;
    lastZoomEventPos = QPoint(-1, -1);
    lastZoomRoundingError = QPointF();
    lastScrollRoundingError = QPointF();
    mousePressButton = Qt::MouseButton::NoButton;
    mousePressModifiers = Qt::KeyboardModifier::NoModifier;
    mousePressPosition = QPoint();
    dragOutPending = false;
    dragOutStart = QPoint();
    middlePanning = false;
    middlePanLast = QPoint();

    zoomBasisScaleFactor = 1.0;

    connect(&imageCore, &QVImageCore::animatedFrameChanged, this,
            &QVGraphicsView::animatedFrameChanged);
    connect(&imageCore, &QVImageCore::fileChanged, this, &QVGraphicsView::postLoad);
    // As eog's list store: a file that leaves the folder leaves the viewer (the neighbour is
    // shown), and files added to the folder join the list.
    connect(&imageCore, &QVImageCore::watchedFolderChanged, this, [this]() {
        const QString current = getCurrentFileDetails().fileInfo.absoluteFilePath();
        if (current.isEmpty())
            return;
        // Keep the old listing when the current file is gone: it is how the neighbour is found.
        if (removeCurrentFileIfGone(current))
            return;
        imageCore.updateFolderInfo();
        emit folderListChanged();
    });
    connect(&imageCore, &QVImageCore::updateLoadedPixmapItem, this,
            &QVGraphicsView::updateLoadedPixmapItem);

    // Should replace the other timer eventually
    expensiveScaleTimerNew = new QTimer(this);
    expensiveScaleTimerNew->setSingleShot(true);
    expensiveScaleTimerNew->setInterval(50);
    connect(expensiveScaleTimerNew, &QTimer::timeout, this, [this] { scaleExpensively(); });

    loadedPixmapItem = new QGraphicsPixmapItem();
    scene->addItem(loadedPixmapItem);

    // Connect to settings signal
    connect(&qvApp->getSettingsManager(), &SettingsManager::settingsUpdated, this,
            &QVGraphicsView::settingsUpdated);
    settingsUpdated();
}

// Events

void QVGraphicsView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    // Like eog: a fitted image stays fitted; a zoomed one keeps its zoom.
    if (fitted) {
        resetScale();
    } else if (getCurrentFileDetails().isPixmapLoaded) {
        const QPointF centre = visibleViewportRect().center();
        placeImage(mapToScene(centre.toPoint()), centre);
    }
}

void QVGraphicsView::dropEvent(QDropEvent *event)
{
    // Never reload from a drag this view started itself.
    if (event->source() == this) {
        event->ignore();
        return;
    }
    QGraphicsView::dropEvent(event);
    loadMimeData(event->mimeData());
}

void QVGraphicsView::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->source() == this) {
        event->ignore();
        return;
    }
    QGraphicsView::dragEnterEvent(event);
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void QVGraphicsView::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->source() == this) {
        event->ignore();
        return;
    }
    QGraphicsView::dragMoveEvent(event);
    event->acceptProposedAction();
}

void QVGraphicsView::dragLeaveEvent(QDragLeaveEvent *event)
{
    QGraphicsView::dragLeaveEvent(event);
    event->accept();
}

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
void QVGraphicsView::enterEvent(QEvent *event)
#else
void QVGraphicsView::enterEvent(QEnterEvent *event)
#endif
{
    QGraphicsView::enterEvent(event);
    viewport()->setCursor(Qt::ArrowCursor);
}

void QVGraphicsView::mousePressEvent(QMouseEvent *event)
{
    const auto startWindowMove = [this, event]() {
#ifdef COCOA_LOADED
        return QVCocoaFunctions::startSystemMove(window());
#else
#  if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        return window()->windowHandle()->startSystemMove();
#  else
        Q_UNUSED(event)
        return false;
#  endif
#endif
    };

    const auto startFallbackWindowMove = [this, event]() {
        mousePressButton = event->button();
        mousePressModifiers = event->modifiers();
        mousePressPosition = event->pos();
    };

    // Check for Ctrl/Cmd drag
    if (event->button() == Qt::LeftButton && event->modifiers().testFlag(Qt::ControlModifier)
        && qvApp->getSettingsManager().getBool(SettingsManager::Setting::CtrlDragWindow)) {
        const auto windowState = window()->windowState();
        if (!windowState.testFlag(Qt::WindowFullScreen)
            && !windowState.testFlag(Qt::WindowMaximized)) {
            if (!startWindowMove()) {
                startFallbackWindowMove();
            }
            return;
        }
    }

    // Check for titlebar region drag
    if (event->button() == Qt::LeftButton) {
        const auto windowState = window()->windowState();
        if (!windowState.testFlag(Qt::WindowFullScreen)
            && !windowState.testFlag(Qt::WindowMaximized)) {
#ifdef COCOA_LOADED
            // Check if click is in titlebar region
            int titlebarHeight = QVCocoaFunctions::getTitlebarHeight(window()->windowHandle());
            if (event->pos().y() <= titlebarHeight) {
                if (!startWindowMove()) {
                    startFallbackWindowMove();
                }
                return;
            }
#endif
        }
    }

    // Like eog, the middle button pans an image larger than the view (and does nothing
    // otherwise).
    if (event->button() == Qt::MiddleButton) {
        if (getCurrentFileDetails().isPixmapLoaded && isImageMovable()) {
            middlePanning = true;
            middlePanLast = event->pos();
            viewport()->setCursor(Qt::ClosedHandCursor);
        }
        event->accept();
        return;
    }

    // Like eog: a left drag pans an image larger than the view, and otherwise drags the file
    // out. When the wheel scrolls instead of zooming, eog's plain left drag never pans, so it
    // always drags the file out. Don't pass the press on, so the view doesn't start a
    // hand-drag that would never see its release once the drag-out takes over.
    const bool wheelScrolls = qvGetSettingInt(ScrollZoom) == 2;
    if (event->button() == Qt::LeftButton && getCurrentFileDetails().isPixmapLoaded
        && (!isImageMovable() || wheelScrolls)) {
        dragOutPending = true;
        dragOutStart = event->pos();
        event->accept();
        return;
    }

    QGraphicsView::mousePressEvent(event);
}

void QVGraphicsView::mouseMoveEvent(QMouseEvent *event)
{
    if (middlePanning) {
        const QPoint delta = event->pos() - middlePanLast;
        middlePanLast = event->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value()
                                        - delta.x() * (isRightToLeft() ? -1 : 1));
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        keepImageInView();
        return;
    }

    if (dragOutPending) {
        if (!event->buttons().testFlag(Qt::LeftButton)) {
            dragOutPending = false;
        } else {
            if ((event->pos() - dragOutStart).manhattanLength()
                >= QApplication::startDragDistance()) {
                dragOutPending = false;
                startDragOut();
            }
            return;
        }
    }

    if (mousePressButton == Qt::LeftButton) {
        if (mousePressModifiers.testFlag(Qt::ControlModifier)
            && !event->modifiers().testFlag(Qt::ControlModifier)) {
            mousePressButton = Qt::NoButton;
            mousePressModifiers = Qt::NoModifier;
            QGraphicsView::mouseMoveEvent(event);
            return;
        }

        const QPoint delta = event->pos() - mousePressPosition;
        window()->move(window()->pos() + delta);
        return;
    }

    QGraphicsView::mouseMoveEvent(event);
    // A left-drag pan clamps like eog's scroll_to.
    if (event->buttons().testFlag(Qt::LeftButton))
        keepImageInView();
}

void QVGraphicsView::mouseReleaseEvent(QMouseEvent *event)
{
    if (middlePanning && event->button() == Qt::MiddleButton) {
        middlePanning = false;
        viewport()->setCursor(Qt::ArrowCursor);
        event->accept();
        return;
    }
    dragOutPending = false;
    mousePressButton = Qt::NoButton;
    mousePressModifiers = Qt::NoModifier;
    QGraphicsView::mouseReleaseEvent(event);
    viewport()->setCursor(Qt::ArrowCursor);
}

bool QVGraphicsView::event(QEvent *event)
{
    // this is for touchpad pinch gestures
    if (event->type() == QEvent::Gesture) {
        auto *gestureEvent = static_cast<QGestureEvent *>(event);
        if (QGesture *pinch = gestureEvent->gesture(Qt::PinchGesture)) {
            auto *pinchGesture = static_cast<QPinchGesture *>(pinch);
            QPinchGesture::ChangeFlags changeFlags = pinchGesture->changeFlags();

            if (changeFlags & QPinchGesture::ScaleFactorChanged) {
                const QPoint hotPoint = mapFromGlobal(pinchGesture->hotSpot().toPoint());
                zoom(pinchGesture->scaleFactor(), hotPoint);
            }

            // Fun rotation stuff maybe later
            //            if (changeFlags & QPinchGesture::RotationAngleChanged) {
            //                qreal rotationDelta = pinchGesture->rotationAngle() -
            //                pinchGesture->lastRotationAngle(); rotate(rotationDelta);
            //                centerOn(loadedPixmapItem);
            //            }
            return true;
        }
    } else if (event->type() == QEvent::NativeGesture) {
        auto *nativeEvent = static_cast<QNativeGestureEvent *>(event);
        if (nativeEvent->gestureType() == Qt::ZoomNativeGesture) {
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
            const QPoint eventPos = nativeEvent->position().toPoint();
#else
            const QPoint eventPos = nativeEvent->pos();
#endif
            zoom(nativeEvent->value() + 1, eventPos);
            return true;
        }
    }
    return QGraphicsView::event(event);
}

void QVGraphicsView::wheelEvent(QWheelEvent *event)
{
#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
    const QPoint eventPos = event->position().toPoint();
#else
    const QPoint eventPos = event->pos();
#endif

    const bool modifierPressed = event->modifiers().testFlag(Qt::ControlModifier);
    bool dontZoom = qvGetSettingInt(ScrollZoom) == 2;
    if (modifierPressed) {
        dontZoom = !dontZoom;
    }

    bool touchDeviceDetected = false;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    // Auto-detect touchpad
    touchDeviceDetected = event->device()->type() == QInputDevice::DeviceType::TouchPad
            || event->device()->type() == QInputDevice::DeviceType::TouchScreen;
    // Real touchpads are likely to exhibit these characteristics in empirical testing
    touchDeviceDetected = touchDeviceDetected && event->phase() != Qt::NoScrollPhase;
    if (touchDeviceDetected && qvGetSettingInt(ScrollZoom) == 1) {
        // If this is a touch device, override setting
        dontZoom = !modifierPressed;
    }
#endif

    // Like eog, Shift + wheel always scrolls sideways.
    if (event->modifiers().testFlag(Qt::ShiftModifier))
        dontZoom = true;

    if (dontZoom) {
        const qreal scrollDivisor = 2.0; // To make scrolling less sensitive
        qreal scrollX = event->angleDelta().x() * (isRightToLeft() ? 1 : -1) / scrollDivisor;
        qreal scrollY = event->angleDelta().y() * -1 / scrollDivisor;

        // Some platforms already turn Shift + wheel into a horizontal delta.
        if ((event->modifiers() & Qt::ShiftModifier) && event->angleDelta().x() == 0)
            std::swap(scrollX, scrollY);

        QPointF targetScrollDelta = QPointF(scrollX, scrollY) - lastScrollRoundingError;
        QPoint roundedScrollDelta = targetScrollDelta.toPoint();

        horizontalScrollBar()->setValue(horizontalScrollBar()->value() + roundedScrollDelta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() + roundedScrollDelta.y());

        lastScrollRoundingError = roundedScrollDelta - targetScrollDelta;

        // eog's scroll_to clamps: scrolling never pulls an image edge inside the view.
        keepImageInView();
        return;
    }

    const int yDelta = event->angleDelta().y();
    const qreal yScale = 120.0;

    if (yDelta == 0)
        return;

    // Like eog, each wheel event is one step; with fractional zoom (or a touchpad) the step is
    // scaled by the size of the delta instead.
    qreal steps = yDelta > 0 ? 1.0 : -1.0;
    if (qvGetSettingBool(FractionalZoom) || touchDeviceDetected)
        steps = yDelta / yScale;

    const qreal multiplier = 1.0 + qvGetSettingInt(ScaleFactor) / 100.0;
    const qreal current = getZoomLevel();
    zoom(QVZoom::steppedZoom(current, steps, multiplier) / current, eventPos);
}

// Functions

QMimeData *QVGraphicsView::getMimeData() const
{
    auto *mimeData = new QMimeData();
    if (!getCurrentFileDetails().isPixmapLoaded)
        return mimeData;

    mimeData->setUrls(
            { QUrl::fromLocalFile(imageCore.getCurrentFileDetails().fileInfo.absoluteFilePath()) });
    mimeData->setImageData(imageCore.getLoadedPixmap().toImage());
    return mimeData;
}

void QVGraphicsView::loadMimeData(const QMimeData *mimeData)
{
    if (mimeData == nullptr)
        return;

    if (!mimeData->hasUrls())
        return;

    const QList<QUrl> urlList = mimeData->urls();

    bool first = true;
    for (const auto &url : urlList) {
        if (first) {
            loadFile(url.toString());
            emit cancelSlideshow();
            first = false;
            continue;
        }
        QVApplication::openFile(url.toString());
    }
}

void QVGraphicsView::loadFile(const QString &fileName)
{
    imageCore.loadFile(fileName);
}

void QVGraphicsView::reloadFile()
{
    if (!getCurrentFileDetails().isPixmapLoaded)
        return;

    imageCore.loadFile(getCurrentFileDetails().fileInfo.absoluteFilePath(), true);
}

void QVGraphicsView::postLoad()
{
    updateLoadedPixmapItem();
    qvApp->getActionManager().addFileToRecentsList(getCurrentFileDetails().fileInfo);

    emit fileChanged();
}

void QVGraphicsView::zoomIn(const QPoint &pos)
{
    const qreal multiplier = 1.0 + qvGetSettingInt(ScaleFactor) / 100.0;
    const qreal current = getZoomLevel();
    zoom(QVZoom::steppedZoom(current, 1, multiplier) / current, pos);
}

void QVGraphicsView::zoomOut(const QPoint &pos)
{
    const qreal multiplier = 1.0 + qvGetSettingInt(ScaleFactor) / 100.0;
    const qreal current = getZoomLevel();
    zoom(QVZoom::steppedZoom(current, -1, multiplier) / current, pos);
}

void QVGraphicsView::zoomInToNextLevel()
{
    setZoomLevel(QVZoom::nextPreferredLevel(getZoomLevel()));
}

void QVGraphicsView::zoomOutToPreviousLevel()
{
    setZoomLevel(QVZoom::previousPreferredLevel(getZoomLevel()));
}

qreal QVGraphicsView::getZoomLevel() const
{
    // absoluteTransform maps original image pixels to logical screen pixels, unmirrored.
    return std::hypot(absoluteTransform.m11(), absoluteTransform.m12());
}

void QVGraphicsView::setZoomLevel(qreal level, const QPoint &pos)
{
    zoom(level / getZoomLevel(), pos);
}

qreal QVGraphicsView::getZoomRelativeToFit() const
{
    return fitZoomLevel > 0 ? getZoomLevel() / fitZoomLevel : 1.0;
}

void QVGraphicsView::zoom(qreal scaleFactor, const QPoint &pos)
{
    if (!getCurrentFileDetails().isPixmapLoaded)
        return;

    // Every zoom (wheel, keys, pinch) is clamped here, as eog clamps in set_zoom.
    const qreal current = getZoomLevel();
    const qreal target = QVZoom::clampedTarget(current, current * scaleFactor,
                                               getCurrentFileDetails().loadedPixmapSize);
    if (current <= 0 || QVZoom::fuzzyEqual(target, current))
        return;
    scaleFactor = target / current;

    fitted = false;
    isOriginalSize = false;

    // Without a position (keyboard), zoom around the centre of the view, as eog does.
    const bool anchored = pos != QPoint(-1, -1) && qvGetSettingBool(CursorZoom);
    const QPoint anchorPos = anchored ? pos : visibleViewportRect().center().toPoint();
    if (anchorPos != lastZoomEventPos) {
        lastZoomEventPos = anchorPos;
        lastZoomRoundingError = QPointF();
    }
    const QPointF scenePos = mapToScene(anchorPos) - lastZoomRoundingError;

    zoomBasisScaleFactor *= scaleFactor;
    setTransform(QTransform(zoomBasis).scale(zoomBasisScaleFactor, zoomBasisScaleFactor));
    absoluteTransform.scale(scaleFactor, scaleFactor);
    updateFilteringMode();

    placeImage(scenePos, anchorPos);
    lastZoomRoundingError = mapToScene(anchorPos) - scenePos;
    notifyZoomIfChanged();

    if (qvGetSettingBool(ScalingEnabled))
        expensiveScaleTimerNew->start();
}

bool QVGraphicsView::isImageMovable() const
{
    if (!getCurrentFileDetails().isPixmapLoaded)
        return false;
    const QRectF imageRect = viewportTransform().mapRect(loadedPixmapItem->sceneBoundingRect());
    const QRectF visible = visibleViewportRect();
    // Half a pixel of slack so rounding at the fitted size doesn't count as movable.
    return imageRect.width() > visible.width() + 0.5 || imageRect.height() > visible.height() + 0.5;
}

void QVGraphicsView::startDragOut()
{
    const QString path = getCurrentFileDetails().fileInfo.absoluteFilePath();
    if (path.isEmpty() || !QFileInfo::exists(path))
        return;

    // Only the file's URL, as eog sends; no image data.
    auto *mimeData = new QMimeData();
    mimeData->setUrls({ QUrl::fromLocalFile(path) });

    // Thumbnail icon from what is already on screen, so a huge image is not rescaled whole.
    QPixmap source = loadedPixmapItem->pixmap();
    const qreal ratio = devicePixelRatioF();
    const QSize iconSize = QSize(128, 128) * ratio;
    if (source.width() > iconSize.width() * 4 || source.height() > iconSize.height() * 4)
        source = source.scaled(iconSize * 4, Qt::KeepAspectRatio, Qt::FastTransformation);
    QPixmap icon = source.scaled(iconSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    icon.setDevicePixelRatio(ratio);

    auto *drag = new QDrag(this);
    drag->setMimeData(mimeData);
    if (!icon.isNull()) {
        drag->setPixmap(icon);
        drag->setHotSpot(
                QPoint(qRound(icon.width() / ratio / 2), qRound(icon.height() / ratio / 2)));
    }
    // eog offers copy, move and link (and ask, which Qt has no action for), copy by default.
    const Qt::DropAction action =
            drag->exec(Qt::CopyAction | Qt::MoveAction | Qt::LinkAction, Qt::CopyAction);
    viewport()->setCursor(Qt::ArrowCursor);
    dragOutFinished(path, action);
}

void QVGraphicsView::dragOutFinished(const QString &path, Qt::DropAction action)
{
    if (removeCurrentFileIfGone(path) || action != Qt::MoveAction)
        return;
    // Some targets report the move as done before they have removed the source. (The folder
    // watch usually catches this first; this covers a folder that could not be watched.)
    QTimer::singleShot(1000, this, [this, path]() { removeCurrentFileIfGone(path); });
}

bool QVGraphicsView::removeCurrentFileIfGone(const QString &path)
{
    // Only if the viewer is still showing that file.
    if (path.isEmpty() || getCurrentFileDetails().fileInfo.absoluteFilePath() != path
        || QFileInfo::exists(path))
        return false;
    emit currentFileRemoved();
    return true;
}

QRectF QVGraphicsView::visibleViewportRect() const
{
#ifdef COCOA_LOADED
    const int obscuredHeight = QVCocoaFunctions::getObscuredHeight(window()->windowHandle());
#else
    const int obscuredHeight = 0;
#endif
    return QRectF(viewport()->rect()).adjusted(0, obscuredHeight, 0, 0);
}

void QVGraphicsView::placeImage(const QPointF &scenePos, const QPointF &viewPos)
{
    const QRectF visible = visibleViewportRect();
    const QTransform toViewport = viewportTransform();
    const QRectF imageRect = toViewport.mapRect(loadedPixmapItem->sceneBoundingRect());
    const QPointF anchorNow = toViewport.map(scenePos);

    // Where the image would start if the anchor point stayed under viewPos.
    moveImageStartTo(imageRect.topLeft() + (viewPos - anchorNow) - visible.topLeft());
}

void QVGraphicsView::keepImageInView()
{
    if (!getCurrentFileDetails().isPixmapLoaded)
        return;
    const QRectF imageRect = viewportTransform().mapRect(loadedPixmapItem->sceneBoundingRect());
    moveImageStartTo(imageRect.topLeft() - visibleViewportRect().topLeft());
}

void QVGraphicsView::moveImageStartTo(const QPointF &anchoredStart)
{
    const QRectF visible = visibleViewportRect();
    const QRectF imageRect = viewportTransform().mapRect(loadedPixmapItem->sceneBoundingRect());

    const qreal targetX = visible.left()
            + QVZoom::constrainedImageStart(imageRect.width(), visible.width(), anchoredStart.x());
    const qreal targetY = visible.top()
            + QVZoom::constrainedImageStart(imageRect.height(), visible.height(),
                                            anchoredStart.y());

    // Moving the image by +d means scrolling by -d (mirrored in right-to-left layouts).
    const qreal shiftX = targetX - imageRect.left();
    const qreal shiftY = targetY - imageRect.top();
    horizontalScrollBar()->setValue(horizontalScrollBar()->value()
                                    - qRound(shiftX * (isRightToLeft() ? -1 : 1)));
    verticalScrollBar()->setValue(verticalScrollBar()->value() - qRound(shiftY));
}

void QVGraphicsView::scaleExpensively()
{
    // Determine if mirrored or flipped
    bool mirrored = false;
    if (transform().m11() < 0)
        mirrored = true;

    bool flipped = false;
    if (transform().m22() < 0)
        flipped = true;

    // If we are above maximum scaling size
    const qreal relativeToFit = getZoomRelativeToFit();
    if ((relativeToFit >= MAX_EXPENSIVE_SCALING_SIZE)
        || (!qvGetSettingBool(ScalingTwoEnabled) && relativeToFit > 1.00001)
        || !isSmoothingWanted()) {
        // Return to original size
        makeUnscaled();
        return;
    }

    // Map size of the original pixmap to the scale acquired in fitting with modification from
    // zooming percentage
    const QRectF mappedRect =
            absoluteTransform.mapRect(QRectF({}, getCurrentFileDetails().loadedPixmapSize));
    const QSizeF mappedPixmapSize = mappedRect.size() * devicePixelRatioF();

    // Undo mirror/flip before new transform
    if (mirrored)
        scale(-1, 1);

    if (flipped)
        scale(1, -1);

    // Set image to scaled version
    loadedPixmapItem->setPixmap(imageCore.scaleExpensively(mappedPixmapSize));

    // Reset transformation
    setTransform(
            QTransform::fromScale(qPow(devicePixelRatioF(), -1), qPow(devicePixelRatioF(), -1)));

    // Redo mirror/flip after new transform
    if (mirrored)
        scale(-1, 1);

    if (flipped)
        scale(1, -1);

    // Set zoombasis
    zoomBasis = transform();
    zoomBasisScaleFactor = 1.0;
}

void QVGraphicsView::makeUnscaled()
{
    // Determine if mirrored or flipped
    bool mirrored = false;
    if (transform().m11() < 0)
        mirrored = true;

    bool flipped = false;
    if (transform().m22() < 0)
        flipped = true;

    // Return to original size
    if (getCurrentFileDetails().isMovieLoaded)
        loadedPixmapItem->setPixmap(getLoadedMovie().currentPixmap());
    else
        loadedPixmapItem->setPixmap(getLoadedPixmap());

    setTransform(absoluteTransform);

    // Redo mirror/flip after new transform
    if (mirrored)
        scale(-1, 1);

    if (flipped)
        scale(1, -1);

    // Reset transformation
    zoomBasis = transform();
    zoomBasisScaleFactor = 1.0;
}

void QVGraphicsView::drawBackground(QPainter *painter, const QRectF &rect)
{
    Q_UNUSED(rect)
    // eog_scroll_view's transparency: behind an image with an alpha channel, a check pattern
    // (the default), a colour, or nothing ("As background": the window's background shows).
    const auto &details = getCurrentFileDetails();
    const int mode = qvGetSettingInt(TransparencyMode);
    if (!details.isPixmapLoaded || !details.hasAlpha || mode == 2)
        return;

    const QRectF imageRect = viewportTransform().mapRect(loadedPixmapItem->sceneBoundingRect());
    painter->save();
    painter->resetTransform();
    if (mode == 0) {
        // CHECK_MEDIUM: 8 px squares in screen pixels, CHECK_GRAY and CHECK_LIGHT, starting at
        // the image's top left corner.
        constexpr int check = 8;
        const qreal dpr = devicePixelRatioF();
        if (checkTile.isNull() || checkTile.devicePixelRatio() != dpr) {
            checkTile = QPixmap(QSize(2 * check, 2 * check) * dpr);
            checkTile.setDevicePixelRatio(dpr);
            checkTile.fill(QColor(0x80, 0x80, 0x80));
            QPainter tilePainter(&checkTile);
            tilePainter.fillRect(check, 0, check, check, QColor(0xcc, 0xcc, 0xcc));
            tilePainter.fillRect(0, check, check, check, QColor(0xcc, 0xcc, 0xcc));
        }
        // Only the part on screen; the tiles stay counted from the image's corner.
        const QRectF visible = imageRect.intersected(QRectF(viewport()->rect()));
        painter->drawTiledPixmap(visible, checkTile, visible.topLeft() - imageRect.topLeft());
    } else {
        painter->fillRect(imageRect, QColor(qvGetSettingString(TransparencyColor)));
    }
    painter->restore();
}

bool QVGraphicsView::isSmoothingWanted() const
{
    // eog_scroll_view's interp_type_in and interp_type_out: "Smooth images when zoomed in" and
    // "... zoomed out". At exactly 100% eog leaves cairo's default filter, which smooths: that
    // matters only with display scaling (one image pixel over 1.5 device pixels, say); without
    // it there is nothing to smooth.
    const qreal level = getZoomLevel();
    if (level > 1.0 + 1e-6)
        return qvGetSettingBool(SmoothZoomIn);
    if (level < 1.0 - 1e-6)
        return qvGetSettingBool(SmoothZoomOut);
    return !qFuzzyCompare(devicePixelRatioF(), 1.0);
}

void QVGraphicsView::updateFilteringMode()
{
    const bool exceededSmoothScaleLimit = getZoomRelativeToFit() >= MAX_FILTERING_SIZE;
    loadedPixmapItem->setTransformationMode(
            !exceededSmoothScaleLimit && qvGetSettingBool(FilteringEnabled) && isSmoothingWanted()
                    ? Qt::SmoothTransformation
                    : Qt::FastTransformation);
}

void QVGraphicsView::animatedFrameChanged(QRect rect)
{
    Q_UNUSED(rect)

    if (qvGetSettingBool(ScalingEnabled)) {
        scaleExpensively();
    } else {
        loadedPixmapItem->setPixmap(getLoadedMovie().currentPixmap());
    }
}

void QVGraphicsView::updateLoadedPixmapItem()
{
    // set pixmap and offset
    loadedPixmapItem->setPixmap(getLoadedPixmap());
    scaledSize = loadedPixmapItem->boundingRect().size().toSize();

    resetScale();

    emit updatedLoadedPixmapItem();
}

void QVGraphicsView::toggleFit()
{
    if (fitted)
        fitted = false;
    else
        resetScale();
}

void QVGraphicsView::resetScale()
{
    if (!getCurrentFileDetails().isPixmapLoaded)
        return;

    fitInViewMarginless(loadedPixmapItem);

    if (qvGetSettingBool(ScalingEnabled))
        expensiveScaleTimerNew->start();
}

void QVGraphicsView::originalSize()
{
    if (isOriginalSize) {
        // If we are at the actual original size
        if (transform() == QTransform()) {
            resetScale(); // back to normal mode
            return;
        }
    }
    makeUnscaled();

    resetTransform();
    centerOn(loadedPixmapItem);

    zoomBasis = transform();
    zoomBasisScaleFactor = 1.0;
    absoluteTransform = transform();

    isOriginalSize = true;
    fitted = false;
    notifyZoomIfChanged();
}

void QVGraphicsView::goToFile(const GoToFileMode &mode, int index)
{
    bool shouldRetryFolderInfoUpdate = false;

    // Update folder info only after a little idle time as an optimization for when
    // the user is rapidly navigating through files.
    if (!getCurrentFileDetails().timeSinceLoaded.isValid()
        || getCurrentFileDetails().timeSinceLoaded.hasExpired(3000)) {
        // Make sure the file still exists because if it disappears from the file listing we'll lose
        // track of our index within the folder. Use the static 'exists' method to avoid caching.
        // If we skip updating now, flag it for retry later once we locate a new file.
        if (QFile::exists(getCurrentFileDetails().fileInfo.absoluteFilePath()))
            imageCore.updateFolderInfo();
        else
            shouldRetryFolderInfoUpdate = true;
    }

    const auto &fileList = getCurrentFileDetails().folderFileInfoList;
    if (fileList.isEmpty())
        return;

    int newIndex = getCurrentFileDetails().loadedIndexInFolder;
    int searchDirection = 0;

    switch (mode) {
    case GoToFileMode::constant: {
        newIndex = index;
        break;
    }
    case GoToFileMode::first: {
        newIndex = 0;
        searchDirection = 1;
        break;
    }
    case GoToFileMode::previous: {
        if (newIndex == 0) {
            if (qvGetSettingBool(LoopFoldersEnabled))
                newIndex = fileList.size() - 1;
            else
                emit cancelSlideshow();
        } else
            newIndex--;
        searchDirection = -1;
        break;
    }
    case GoToFileMode::next: {
        if (fileList.size() - 1 == newIndex) {
            if (qvGetSettingBool(LoopFoldersEnabled))
                newIndex = 0;
            else
                emit cancelSlideshow();
        } else
            newIndex++;
        searchDirection = 1;
        break;
    }
    case GoToFileMode::last: {
        newIndex = fileList.size() - 1;
        searchDirection = -1;
        break;
    }
    case GoToFileMode::random: {
        if (fileList.size() > 1) {
            int randomIndex;
            do {
                randomIndex = QRandomGenerator::global()->bounded(int(fileList.size()));
            } while (randomIndex == newIndex);
            newIndex = randomIndex;
        }
        searchDirection = 1;
        break;
    }
    }

    if (searchDirection != 0) {
        while (searchDirection == 1 && newIndex < fileList.size() - 1
               && !QFile::exists(fileList.value(newIndex).absoluteFilePath))
            newIndex++;
        while (searchDirection == -1 && newIndex > 0
               && !QFile::exists(fileList.value(newIndex).absoluteFilePath))
            newIndex--;
    }

    const QString nextImageFilePath = fileList.value(newIndex).absoluteFilePath;

    if (!QFile::exists(nextImageFilePath)
        || nextImageFilePath == getCurrentFileDetails().fileInfo.absoluteFilePath())
        return;

    if (shouldRetryFolderInfoUpdate) {
        // If the user just deleted a file through qView, closeImage will have been called which
        // empties currentFileDetails.fileInfo. In this case updateFolderInfo can't infer the
        // directory from fileInfo like it normally does, so we'll explicity pass in the folder
        // here.
        imageCore.updateFolderInfo(QFileInfo(nextImageFilePath).path());
    }

    loadFile(nextImageFilePath);
}

void QVGraphicsView::fitInViewMarginless(const QRectF &rect)
{
    const QSize imageSize = getCurrentFileDetails().loadedPixmapSize;
    if (!scene() || rect.isEmpty() || imageSize.isEmpty())
        return;

    QSizeF fitSize = imageSize;
    switch (qvGetSettingInt(CropMode)) { // should be enum tbh
    case 1: // only take into account height
        fitSize.setWidth(0);
        break;
    case 2: // only take into account width
        fitSize.setHeight(0);
        break;
    }

    // Like eog: shrink to fit but don't enlarge small images in a window; fullscreen enlarges
    // unless "Expand images to fit screen" (eog's fullscreen upscale) is off.
    const bool upscale = qvGetSettingBool(PastActualSizeEnabled)
            || (window()->windowState().testFlag(Qt::WindowFullScreen)
                && qvGetSettingBool(FullscreenUpscale));
    const qreal fit =
            QVZoom::fitZoom(fitSize, visibleViewportRect().size(), QVZoom::fitMargin, upscale);

    // Reset the view scale to 1:1, keeping any mirror or flip.
    const QRectF unity = transform().mapRect(QRectF(0, 0, 1, 1));
    if (unity.isEmpty())
        return;
    scale(1 / unity.width(), 1 / unity.height());

    // The item may hold a pre-scaled pixmap, so scale it to show the original size at `fit`.
    const qreal itemScale = fit * imageSize.width() / rect.width();
    scale(itemScale, itemScale);
    absoluteTransform = QTransform::fromScale(fit, fit);

    zoomBasis = transform();
    zoomBasisScaleFactor = 1.0;
    isOriginalSize = false;
    fitted = true;
    fitZoomLevel = fit;
    updateFilteringMode();

    centerOn(rect.center());
    notifyZoomIfChanged();
}

void QVGraphicsView::notifyZoomIfChanged()
{
    const qreal level = getZoomLevel();
    if (lastNotifiedZoom >= 0 && QVZoom::fuzzyEqual(level, lastNotifiedZoom))
        return;
    lastNotifiedZoom = level;
    emit zoomLevelChanged(level);
}

void QVGraphicsView::fitInViewMarginless(const QGraphicsItem *item)
{
    return fitInViewMarginless(item->sceneBoundingRect());
}

void QVGraphicsView::centerOn(const QPointF &pos)
{
#ifdef COCOA_LOADED
    int obscuredHeight = QVCocoaFunctions::getObscuredHeight(window()->windowHandle());
#else
    int obscuredHeight = 0;
#endif

    qreal width = viewport()->width();
    qreal height = viewport()->height() - obscuredHeight;
    QPointF viewPoint = transform().map(pos);

    if (isRightToLeft()) {
        qint64 horizontal = 0;
        horizontal += horizontalScrollBar()->minimum();
        horizontal += horizontalScrollBar()->maximum();
        horizontal -= int(viewPoint.x() - width / 2.0);
        horizontalScrollBar()->setValue(horizontal);
    } else {
        horizontalScrollBar()->setValue(int(viewPoint.x() - width / 2.0));
    }

    verticalScrollBar()->setValue(int(viewPoint.y() - obscuredHeight - (height / 2.0)));
}

void QVGraphicsView::centerOn(qreal x, qreal y)
{
    centerOn(QPointF(x, y));
}

void QVGraphicsView::centerOn(const QGraphicsItem *item)
{
    centerOn(item->sceneBoundingRect().center());
}

void QVGraphicsView::settingsUpdated()
{
    if (getCurrentFileDetails().isPixmapLoaded)
        resetScale();
    // The transparency setting is read when painting.
    viewport()->update();
}

void QVGraphicsView::closeImage()
{
    // The next image announces its level even if it is the same as this one's.
    lastNotifiedZoom = -1.0;
    imageCore.closeImage();
}

void QVGraphicsView::jumpToNextFrame()
{
    imageCore.jumpToNextFrame();
}

void QVGraphicsView::setPaused(const bool &desiredState)
{
    imageCore.setPaused(desiredState);
}

void QVGraphicsView::setSpeed(const int &desiredSpeed)
{
    imageCore.setSpeed(desiredSpeed);
}

void QVGraphicsView::rotateImage(int rotation)
{
    imageCore.rotateImage(rotation);
}
