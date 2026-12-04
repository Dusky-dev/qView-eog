#include "qvwindowplatform.h"

#include <QGuiApplication>
#include <QImage>
#include <QWidget>
#include <QWindow>
#include <cmath>

QImage QVWindowPlatform::shadowSource(int radius, int strongest)
{
    // A soft fall-off from the window's edge, drawn by the window manager outside the window,
    // so the window itself stays opaque.
    QImage image(2 * radius + 1, 2 * radius + 1, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < image.height(); y++) {
        for (int x = 0; x < image.width(); x++) {
            const qreal distance = std::hypot(qAbs(x - radius), qAbs(y - radius));
            const qreal fall = distance >= radius ? 0 : 1 - distance / radius;
            image.setPixel(x, y, qRgba(0, 0, 0, qRound(strongest * fall * fall)));
        }
    }
    return image;
}

// Platform headers last: the X11 ones define macros such as None and Bool.
#ifdef QV_WINDOW_SHADOW
#  include <KWindowShadow>
#  include <KWindowShadowTile>
#endif
#ifdef QV_WINDOW_WAYLAND
#  include <qpa/qplatformnativeinterface.h>
#  include <wayland-client.h>
#  include "xdg-shell-client-protocol.h"
#endif
#ifdef QV_WINDOW_X11
#  if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#    include <QX11Info>
#  endif
#  include <X11/Xlib.h>
#endif

bool QVWindowPlatform::showWindowMenu(QWindow *window, const QPoint &windowPos,
                                      const QPoint &globalPos)
{
    if (!window)
        return false;
    const QString platform = QGuiApplication::platformName();
#if defined(QV_WINDOW_WAYLAND) && QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (platform == "wayland") {
        auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        auto *toplevel = static_cast<xdg_toplevel *>(
                QGuiApplication::platformNativeInterface()->nativeResourceForWindow("xdg_toplevel",
                                                                                    window));
        if (!wayland || !toplevel || !wayland->lastInputSeat())
            return false;
        // The seat and serial of the press that asked for the menu.
        xdg_toplevel_show_window_menu(toplevel, wayland->lastInputSeat(),
                                      wayland->lastInputSerial(), windowPos.x(), windowPos.y());
        return true;
    }
#endif
#ifdef QV_WINDOW_X11
    if (platform == "xcb") {
#  if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        Display *display = QX11Info::display();
#  else
        auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
        Display *display = x11 ? x11->display() : nullptr;
#  endif
        if (!display)
            return false;
        // As GTK does: give up the pointer grab, then ask the window manager (KWin since 2022).
        const qreal ratio = window->devicePixelRatio();
        XUngrabPointer(display, CurrentTime);
        XEvent message{};
        message.xclient.type = ClientMessage;
        message.xclient.window = static_cast<Window>(window->winId());
        message.xclient.message_type = XInternAtom(display, "_GTK_SHOW_WINDOW_MENU", False);
        message.xclient.format = 32;
        message.xclient.data.l[0] = 0;
        message.xclient.data.l[1] = static_cast<long>(globalPos.x() * ratio);
        message.xclient.data.l[2] = static_cast<long>(globalPos.y() * ratio);
        XSendEvent(display, DefaultRootWindow(display), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &message);
        XFlush(display);
        return true;
    }
#endif
    Q_UNUSED(windowPos)
    Q_UNUSED(globalPos)
    Q_UNUSED(platform)
    return false;
}

bool QVWindowPlatform::setShadow(QWidget *window, bool on)
{
#ifdef QV_WINDOW_SHADOW
    if (!window || !window->windowHandle())
        return false;
    auto *shadow = window->findChild<KWindowShadow *>("windowShadow", Qt::FindDirectChildrenOnly);
    if (!shadow) {
        if (!on)
            return false;
        const int r = 24;
        const QImage image = shadowSource(r);
        const auto tile = [&image](int x, int y, int w, int h) {
            auto made = KWindowShadowTile::Ptr::create();
            made->setImage(image.copy(x, y, w, h));
            return made;
        };
        shadow = new KWindowShadow(window);
        shadow->setObjectName("windowShadow");
        shadow->setTopLeftTile(tile(0, 0, r, r));
        shadow->setTopTile(tile(r, 0, 1, r));
        shadow->setTopRightTile(tile(r + 1, 0, r, r));
        shadow->setRightTile(tile(r + 1, r, r, 1));
        shadow->setBottomRightTile(tile(r + 1, r + 1, r, r));
        shadow->setBottomTile(tile(r, r + 1, 1, r));
        shadow->setBottomLeftTile(tile(0, r + 1, r, r));
        shadow->setLeftTile(tile(0, r, r, 1));
        shadow->setPadding(QMargins(r, r, r, r));
        shadow->setWindow(window->windowHandle());
    }
    if (on && !shadow->isCreated())
        shadow->create();
    else if (!on && shadow->isCreated())
        shadow->destroy();
    return shadow->isCreated();
#else
    Q_UNUSED(window)
    Q_UNUSED(on)
    return false;
#endif
}
