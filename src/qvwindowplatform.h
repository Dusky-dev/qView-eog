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
// overlap and cornerRadius as for shadowSource; a shadow already made is made again when they
// change.
bool setShadow(QWidget *window, bool on, int overlap = 0, qreal cornerRadius = 0);
// The shadow's look: a (2 (radius + overlap) + 1)² black image fading out from its middle
// (2 overlap + 1)² square, which stands for the window, with corners rounded by cornerRadius;
// the tiles are cut from it. The corner tiles reach overlap px under the window, so the shadow
// shows through its rounded corners, as Breeze's does.
QImage shadowSource(int radius = 24, int strongest = 110, int overlap = 0, qreal cornerRadius = 0);
// The window may have see-through parts: Wayland, X11 with a compositing manager (and the
// offscreen platform, for tests). Ask before the window is first shown.
bool canBeSeeThrough();
} // namespace QVWindowPlatform

#endif // QVWINDOWPLATFORM_H
