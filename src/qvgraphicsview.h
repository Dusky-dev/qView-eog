#ifndef QVGRAPHICSVIEW_H
#define QVGRAPHICSVIEW_H

#include "qvimagecore.h"
#include <QGraphicsView>
#include <QImageReader>
#include <QMimeData>
#include <QDir>
#include <QTimer>
#include <QFileInfo>

class QVGraphicsView : public QGraphicsView
{
    Q_OBJECT

public:
    QVGraphicsView(QWidget *parent = nullptr);

    enum class ScaleMode { resetScale, zoom };
    Q_ENUM(ScaleMode)

    enum class GoToFileMode { constant, first, previous, next, last, random };
    Q_ENUM(GoToFileMode)

    QMimeData *getMimeData() const;
    void loadMimeData(const QMimeData *mimeData);
    void loadFile(const QString &fileName);

    void reloadFile();

    void zoomIn(const QPoint &pos = QPoint(-1, -1));

    void zoomOut(const QPoint &pos = QPoint(-1, -1));

    // Jump to the next / previous of eog's preferred zoom levels (Ctrl + / Ctrl -).
    void zoomInToNextLevel();
    void zoomOutToPreviousLevel();

    void zoom(qreal scaleFactor, const QPoint &pos = QPoint(-1, -1));

    // Absolute zoom: 1.0 shows one image pixel per logical screen pixel.
    qreal getZoomLevel() const;
    void setZoomLevel(qreal level, const QPoint &pos = QPoint(-1, -1));
    bool isFitted() const { return fitted; }

    // True when the image is larger than the view on some axis, so a left drag pans it.
    // Otherwise a left drag drags the file out to other programs, as in eog.
    bool isImageMovable() const;

    // Called when a drag-out of `path` ends with `action`. If the drop target moved the file
    // away, emits currentFileRemoved (now, or after a short wait for a target that finishes
    // the move after the drop).
    void dragOutFinished(const QString &path, Qt::DropAction action);

    // If `path` is the file on show and it no longer exists, emits currentFileRemoved and
    // returns true. Shared by drag-out and the folder watch so a file is dropped only once.
    bool removeCurrentFileIfGone(const QString &path);

    void scaleExpensively();
    void makeUnscaled();

    void resetScale();

    // eog's toggle-zoom-fit: fit the image, or if it is already fitted, leave fit mode at
    // the current zoom so a window resize no longer refits it.
    void toggleFit();
    void originalSize();

    void goToFile(const GoToFileMode &mode, int index = 0);

    void settingsUpdated();

    void closeImage();
    void jumpToNextFrame();
    void setPaused(const bool &desiredState);
    void setSpeed(const int &desiredSpeed);
    void rotateImage(int rotation);

    const QVImageCore::FileDetails &getCurrentFileDetails() const
    {
        return imageCore.getCurrentFileDetails();
    }
    const QPixmap &getLoadedPixmap() const { return imageCore.getLoadedPixmap(); }
    const QMovie &getLoadedMovie() const { return imageCore.getLoadedMovie(); }

signals:
    void cancelSlideshow();

    void fileChanged();

    // The file on show no longer exists, for example because a drag-out moved it.
    void currentFileRemoved();

    // The folder listing was refreshed after a change on disk (count or position may differ).
    void folderListChanged();

    // The zoom level (as getZoomLevel) changed: wheel, keys, fit, resize refit, a new image.
    void zoomLevelChanged(qreal level);

    void updatedLoadedPixmapItem();

protected:
    void wheelEvent(QWheelEvent *event) override;

    void drawBackground(QPainter *painter, const QRectF &rect) override;

    void resizeEvent(QResizeEvent *event) override;

    void dropEvent(QDropEvent *event) override;

    void dragEnterEvent(QDragEnterEvent *event) override;

    void dragMoveEvent(QDragMoveEvent *event) override;

    void dragLeaveEvent(QDragLeaveEvent *event) override;

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEvent *event) override;
#else
    void enterEvent(QEnterEvent *event) override;
#endif

    void mousePressEvent(QMouseEvent *event) override;

    void mouseMoveEvent(QMouseEvent *event) override;

    void mouseReleaseEvent(QMouseEvent *event) override;

    bool event(QEvent *event) override;

    void fitInViewMarginless(const QRectF &rect);
    void fitInViewMarginless(const QGraphicsItem *item);

    void centerOn(const QPointF &pos);

    void centerOn(qreal x, qreal y);

    void centerOn(const QGraphicsItem *item);

private slots:
    void animatedFrameChanged(QRect rect);

    void postLoad();

    void updateLoadedPixmapItem();

private:
    void updateFilteringMode();
    bool isSmoothingWanted() const;
    QPixmap checkTile;

    // Zoom level relative to the fitted size; the scaling thresholds are expressed in it.
    qreal getZoomRelativeToFit() const;

    // The part of the viewport the image is shown in (excludes a macOS titlebar overlay).
    QRectF visibleViewportRect() const;

    // Scroll so the scene point stays under viewPos where the image is larger than the
    // view, centre the image on axes where it is smaller, and never leave a gap at an edge.
    void placeImage(const QPointF &scenePos, const QPointF &viewPos);

    // Clamp the current position like eog's scroll_to: centre on axes where the image is
    // smaller than the view, and never leave a gap at an edge.
    void keepImageInView();

    // Move the image's leading edges to anchoredStart (relative to the visible area), then
    // apply the same constraint.
    void moveImageStartTo(const QPointF &anchoredStart);

    void startDragOut();

    QGraphicsPixmapItem *loadedPixmapItem;

    constexpr static qreal MAX_EXPENSIVE_SCALING_SIZE = 3;

    // Set to too high a value to activate for now...
    constexpr static qreal MAX_FILTERING_SIZE = 5000;

    QSize scaledSize;
    bool isOriginalSize;
    // True while the view shows the fitted size; it then refits when the window resizes.
    bool fitted;
    // Absolute zoom level of the last fit.
    qreal fitZoomLevel;
    QPoint lastZoomEventPos;

    // Emits zoomLevelChanged if the level differs from the one last announced. Called once at
    // the end of each operation that changes the zoom; negative means nothing announced yet.
    void notifyZoomIfChanged();
    qreal lastNotifiedZoom = -1.0;
    QPointF lastZoomRoundingError;
    QPointF lastScrollRoundingError;

    QTransform absoluteTransform;
    QTransform zoomBasis;
    qreal zoomBasisScaleFactor;

    QVImageCore imageCore{ this };

    QTimer *expensiveScaleTimerNew;
    QPointF centerPoint;
    Qt::MouseButton mousePressButton;
    Qt::KeyboardModifiers mousePressModifiers;
    QPoint mousePressPosition;

    // A left press on an image that cannot be panned, which becomes a drag-out once the
    // mouse moves far enough.
    bool dragOutPending;
    QPoint dragOutStart;

    // A middle-button pan in progress, as in eog.
    bool middlePanning;
    QPoint middlePanLast;
};
#endif // QVGRAPHICSVIEW_H
