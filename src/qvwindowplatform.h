#ifndef QVWINDOWPLATFORM_H
#define QVWINDOWPLATFORM_H

#include <QImage>
#include <QPoint>

class QWidget;
class QWindow;

// The desktop calls a frameless window needs, each optional at build time: each returns false
// where it can't do anything (the window still works without them).
namespace QVWindowPlatform {
// Asks the window manager for its window menu at windowPos (window coordinates; globalPos for
// X11). Must be called while handling the press that asks for it.
bool showWindowMenu(QWindow *window, const QPoint &windowPos, const QPoint &globalPos);
// A shadow drawn by the window manager round the window (KWin), or none.
bool setShadow(QWidget *window, bool on);
// The shadow's look: a (2 radius + 1)² black image fading out from the centre pixel, which
// stands for the window; the tiles are cut from it.
QImage shadowSource(int radius = 24, int strongest = 110);
} // namespace QVWindowPlatform

#endif // QVWINDOWPLATFORM_H
