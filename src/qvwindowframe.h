#ifndef QVWINDOWFRAME_H
#define QVWINDOWFRAME_H

#include <QObject>
#include <QPoint>

class QMainWindow;
class QVZoomBar;
class QWidget;

// eog's header bar as the window's title bar: the window is frameless, the bar carries the
// title and window buttons, its empty space moves and maximises the window and opens the
// window manager's menu, thin grips on the edges resize it, and a 1 px outline (and, where the
// window manager draws one, a shadow) marks its edge. The window manager does the moving and
// resizing, so snapping and tiling keep working.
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

    // Call before the window is first shown.
    QVWindowFrame(QMainWindow *window, QVZoomBar *bar);

    void toggleMaximized();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateFrame();
    bool isBarEmptySpace(const QPoint &barPos) const;

    QMainWindow *window;
    QVZoomBar *bar;
    QList<QWidget *> grips;
    QWidget *outline;
    QPoint pressPos;
    bool pressed = false;
    bool shownOnce = false;
};

#endif // QVWINDOWFRAME_H
