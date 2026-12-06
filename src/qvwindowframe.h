#ifndef QVWINDOWFRAME_H
#define QVWINDOWFRAME_H

#include <QObject>
#include <QPoint>
#include <QRegion>

class QMainWindow;
class QVZoomBar;
class QWidget;

// eog's header bar as the window's title bar: the window is frameless, the bar carries the
// title and window buttons, its empty space moves and maximises the window and opens the
// window manager's menu, thin grips on the edges resize it, and a 1 px outline (and, where the
// window manager draws one, a shadow) marks its edge. The window manager does the moving and
// resizing, so snapping and tiling keep working. Where the window can be see-through, its
// corners are rounded as Breeze rounds a window's (not while maximised or fullscreen).
class QVWindowFrame : public QObject
{
    Q_OBJECT

public:
    static constexpr int gripSize = 5;
    static constexpr int cornerLength = 16;

    // Linux, unless the system title bar is chosen in the options.
    static bool wanted();
    // The edges a press at pos would resize: within gripSize of an edge, both edges within
    // cornerLength of a corner.
    static Qt::Edges edgesAt(const QSize &windowSize, const QPoint &pos);
    // The outline's mask: its 1 px edge, and with rounded corners the corner squares too,
    // whose outside it clears.
    static QRegion outlineMask(const QRect &rect, qreal cornerRadius);

    // Call before the window is first shown.
    QVWindowFrame(QMainWindow *window, QVZoomBar *bar);

    void toggleMaximized();
    // 0 where the corners are square (no see-through window), even while maximised.
    qreal cornerRadius() const { return radius; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateFrame();
    bool isBarEmptySpace(const QPoint &barPos) const;

    QMainWindow *window;
    QVZoomBar *bar;
    QList<QWidget *> grips;
    QWidget *outline;
    qreal radius = 0;
    QPoint pressPos;
    bool pressed = false;
    bool shownOnce = false;
};

#endif // QVWINDOWFRAME_H
