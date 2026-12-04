// THROWAWAY SPIKE: see onebarspike.h. Not designed, not tested; to be reverted.
#include "onebarspike.h"
#include "qvzoombar.h"

#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QEvent>
#include <QGuiApplication>
#include <QLabel>
#include <QLayout>
#include <QMainWindow>
#include <QMouseEvent>
#include <QStyle>
#include <QElapsedTimer>
#include <QPainter>
#include <QTimer>
#include <QToolButton>
#include <QWindow>
#include <cmath>
#include <cstdio>

namespace {
constexpr int edgeZone = 5;

// Defined at the end of the file, after the platform headers.
void showWindowMenu(QWindow *window, const QPoint &local, const QPoint &global);
void installShadow(QWidget *window);

// A 1 px outline round the window, drawn over the edge pixels only (a masked overlay).
class Outline : public QWidget
{
public:
    explicit Outline(QWidget *window) : QWidget(window)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        window->installEventFilter(this);
        fit();
    }

    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::Resize || event->type() == QEvent::WindowStateChange)
            fit();
        return false;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        const QColor background = palette().color(QPalette::Window);
        painter.setPen(background.lightness() < 128 ? background.lighter(170)
                                                    : background.darker(140));
        painter.drawRect(rect().adjusted(0, 0, -1, -1));
    }

private:
    void fit()
    {
        const QWidget *window = parentWidget();
        if (window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen)) {
            hide();
            return;
        }
        setGeometry(window->rect());
        setMask(QRegion(rect()).subtracted(QRegion(rect().adjusted(1, 1, -1, -1))));
        show();
        raise();
    }
};

QPoint globalPosOf(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

QToolButton *windowButton(QWidget *parent, const QString &iconName, const QString &text)
{
    auto *button = new QToolButton(parent);
    button->setFocusPolicy(Qt::NoFocus);
    button->setAutoRaise(true);
    const QIcon icon = QIcon::fromTheme(iconName + "-symbolic", QIcon::fromTheme(iconName));
    if (icon.isNull())
        button->setText(text);
    else
        button->setIcon(icon);
    return button;
}

class Filter : public QObject
{
public:
    Filter(QMainWindow *window, QVZoomBar *bar) : QObject(window), window(window), bar(bar) { }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        const QEvent::Type type = event->type();
        if (watched == window)
            traceWindow(event);
        if (type != QEvent::MouseButtonPress && type != QEvent::MouseMove
            && type != QEvent::MouseButtonDblClick && type != QEvent::MouseButtonRelease)
            return false;
        auto *widget = qobject_cast<QWidget *>(watched);
        if (!widget || widget->window() != window)
            return false;
        auto *mouse = static_cast<QMouseEvent *>(event);
        const QPoint global = globalPosOf(mouse);

        // Edge resize, anywhere in the window (children cover the edges).
        const bool resizable =
                !(window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen));
        const Qt::Edges edges = resizable ? edgesAt(window->mapFromGlobal(global)) : Qt::Edges();
        if (type == QEvent::MouseMove && mouse->buttons() == Qt::NoButton)
            setResizeCursor(edges);
        if (type == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton && edges) {
            setResizeCursor({});
            window->windowHandle()->startSystemResize(edges);
            return true;
        }

        // Move and maximise from the bar's empty space (events the bar's controls don't take).
        if (watched != bar)
            return false;
        if (type == QEvent::MouseButtonDblClick && mouse->button() == Qt::LeftButton) {
            toggleMaximized();
            return true;
        }
        if (type == QEvent::MouseButtonPress && mouse->button() == Qt::RightButton) {
            showWindowMenu(window->windowHandle(), bar->mapTo(window, mouse->pos()), global);
            return true;
        }
        if (type == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton) {
            pressPos = global;
            pressed = true;
            return true;
        }
        if (type == QEvent::MouseButtonRelease) {
            pressed = false;
            return false;
        }
        if (type == QEvent::MouseMove && pressed && (mouse->buttons() & Qt::LeftButton)
            && (global - pressPos).manhattanLength() >= QApplication::startDragDistance()) {
            pressed = false;
            window->windowHandle()->startSystemMove();
            return true;
        }
        return false;
    }

    void toggleMaximized()
    {
        if (window->isMaximized())
            window->showNormal();
        else
            window->showMaximized();
    }

private:
    // The first seconds' size changes, to see where a first-open size goes.
    void traceWindow(QEvent *event)
    {
        if (!clock.isValid())
            clock.start();
        if (event->type() == QEvent::Show && !shadowDone) {
            shadowDone = true;
            QTimer::singleShot(0, window, [this]() { installShadow(window); });
        }
        if (clock.elapsed() > 4000)
            return;
        if (event->type() == QEvent::Resize)
            std::fprintf(stderr, "qeog one-bar spike: %lld ms resize to %d x %d\n",
                         static_cast<long long>(clock.elapsed()),
                         static_cast<QResizeEvent *>(event)->size().width(),
                         static_cast<QResizeEvent *>(event)->size().height());
        else if (event->type() == QEvent::WindowStateChange)
            std::fprintf(stderr, "qeog one-bar spike: %lld ms window state %d\n",
                         static_cast<long long>(clock.elapsed()),
                         static_cast<int>(window->windowState()));
    }

    Qt::Edges edgesAt(const QPoint &pos) const
    {
        Qt::Edges edges;
        if (pos.x() < edgeZone)
            edges |= Qt::LeftEdge;
        if (pos.x() >= window->width() - edgeZone)
            edges |= Qt::RightEdge;
        if (pos.y() < edgeZone)
            edges |= Qt::TopEdge;
        if (pos.y() >= window->height() - edgeZone)
            edges |= Qt::BottomEdge;
        return edges;
    }

    void setResizeCursor(Qt::Edges edges)
    {
        Qt::CursorShape shape = Qt::ArrowCursor;
        if (edges == (Qt::LeftEdge | Qt::TopEdge) || edges == (Qt::RightEdge | Qt::BottomEdge))
            shape = Qt::SizeFDiagCursor;
        else if (edges == (Qt::RightEdge | Qt::TopEdge) || edges == (Qt::LeftEdge | Qt::BottomEdge))
            shape = Qt::SizeBDiagCursor;
        else if (edges & (Qt::LeftEdge | Qt::RightEdge))
            shape = Qt::SizeHorCursor;
        else if (edges & (Qt::TopEdge | Qt::BottomEdge))
            shape = Qt::SizeVerCursor;
        if (edges && !overriding) {
            QGuiApplication::setOverrideCursor(QCursor(shape));
            overriding = true;
        } else if (edges) {
            QGuiApplication::changeOverrideCursor(QCursor(shape));
        } else if (overriding) {
            QGuiApplication::restoreOverrideCursor();
            overriding = false;
        }
    }

    QMainWindow *window;
    QVZoomBar *bar;
    QPoint pressPos;
    bool pressed = false;
    bool overriding = false;
    bool shadowDone = false;
    QElapsedTimer clock;
};
} // namespace

bool OneBarSpike::enabled()
{
#if defined Q_OS_LINUX
    return qEnvironmentVariableIntValue("QEOG_ONE_BAR") == 1;
#else
    return false;
#endif
}

void OneBarSpike::install(QMainWindow *window, QVZoomBar *bar)
{
    std::fprintf(stderr, "qeog one-bar spike: platform %s, Qt %s\n",
                 qPrintable(QGuiApplication::platformName()), qVersion());
    window->setWindowFlag(Qt::FramelessWindowHint, true);

    // The file name, centred between the zoom box and the right-hand buttons.
    auto *title = new QLabel(window->windowTitle(), bar);
    title->setAlignment(Qt::AlignCenter);
    title->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    title->setMinimumWidth(1); // a long name must not widen the window
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    QFont font = title->font();
    font.setBold(true);
    title->setFont(font);
    QObject::connect(window, &QWidget::windowTitleChanged, title, &QLabel::setText);
    QAction *before = nullptr;
    for (QAction *action : bar->actions())
        if (bar->widgetForAction(action)
            && bar->widgetForAction(action)->objectName() == "fullscreenButton")
            before = action;
    bar->insertWidget(before, title);
    // The bar's own spacer gives way to the title.
    for (QAction *action : bar->actions()) {
        QWidget *spacer = bar->widgetForAction(action);
        if (spacer && spacer != title && !qobject_cast<QToolButton *>(spacer)
            && spacer->objectName().isEmpty()
            && spacer->sizePolicy().horizontalPolicy() == QSizePolicy::Expanding)
            action->setVisible(false);
    }

    auto *filter = new Filter(window, bar);
    bar->addSeparator();
    auto *minimize = windowButton(bar, "window-minimize", "_");
    QObject::connect(minimize, &QToolButton::clicked, window, &QWidget::showMinimized);
    bar->addWidget(minimize);
    auto *maximize = windowButton(bar, "window-maximize", QString::fromUtf8("□"));
    QObject::connect(maximize, &QToolButton::clicked, window,
                     [filter]() { filter->toggleMaximized(); });
    bar->addWidget(maximize);
    auto *close = windowButton(bar, "window-close", QString::fromUtf8("×"));
    QObject::connect(close, &QToolButton::clicked, window, &QWidget::close);
    bar->addWidget(close);

    // Never narrower than the bar's controls: the file name gives way, the buttons stay.
    int needed = 60;
    for (QAction *action : bar->actions()) {
        QWidget *widget = bar->widgetForAction(action);
        if (widget && widget != title && action->isVisible())
            needed += widget->sizeHint().width() + bar->layout()->spacing();
    }
    const QMargins margins = bar->contentsMargins() + bar->layout()->contentsMargins();
    window->setMinimumWidth(needed + margins.left() + margins.right());

    new Outline(window);

    qApp->installEventFilter(filter);

    // Report the size the window settled at, for comparing first-open sizes.
    QTimer::singleShot(1500, window, [window]() {
        std::fprintf(stderr, "qeog one-bar spike: window %d x %d, bar %d px\n", window->width(),
                     window->height(), window->findChild<QVZoomBar *>()->height());
    });
}

// ---- Platform parts: after the Qt code, since the X11 headers define macros such as None.

#ifdef QEOG_SPIKE_KWS
#  include <KWindowShadow>
#  include <KWindowShadowTile>
#endif
#ifdef QEOG_SPIKE_WAYLAND
#  include <qpa/qplatformnativeinterface.h>
#  include <wayland-client.h>
#  include "xdg-shell-client-protocol.h"
#endif
#ifdef QEOG_SPIKE_X11
#  if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#    include <QX11Info>
#  endif
#  include <X11/Xlib.h>
#endif

namespace {
void showWindowMenu(QWindow *window, const QPoint &local, const QPoint &global)
{
    const QString platform = QGuiApplication::platformName();
#ifdef QEOG_SPIKE_WAYLAND
    if (platform == "wayland") {
#  if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        auto *toplevel = static_cast<xdg_toplevel *>(
                QGuiApplication::platformNativeInterface()->nativeResourceForWindow("xdg_toplevel",
                                                                                    window));
        std::fprintf(stderr, "qeog one-bar spike: window menu (wayland) toplevel %p seat %p\n",
                     static_cast<void *>(toplevel),
                     wayland ? static_cast<void *>(wayland->lastInputSeat()) : nullptr);
        if (wayland && toplevel && wayland->lastInputSeat())
            xdg_toplevel_show_window_menu(toplevel, wayland->lastInputSeat(),
                                          wayland->lastInputSerial(), local.x(), local.y());
#  else
        std::fprintf(stderr, "qeog one-bar spike: window menu needs Qt 6.5 on Wayland\n");
#  endif
        return;
    }
#endif
#ifdef QEOG_SPIKE_X11
    if (platform == "xcb") {
#  if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        Display *display = QX11Info::display();
#  else
        auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
        Display *display = x11 ? x11->display() : nullptr;
#  endif
        if (!display)
            return;
        // As GTK does: give up the pointer grab, then ask the window manager (KWin since 2022).
        const qreal ratio = window->devicePixelRatio();
        XUngrabPointer(display, CurrentTime);
        XEvent message{};
        message.xclient.type = ClientMessage;
        message.xclient.window = static_cast<Window>(window->winId());
        message.xclient.message_type = XInternAtom(display, "_GTK_SHOW_WINDOW_MENU", False);
        message.xclient.format = 32;
        message.xclient.data.l[0] = 0;
        message.xclient.data.l[1] = static_cast<long>(global.x() * ratio);
        message.xclient.data.l[2] = static_cast<long>(global.y() * ratio);
        XSendEvent(display, DefaultRootWindow(display), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &message);
        XFlush(display);
        std::fprintf(stderr, "qeog one-bar spike: window menu (x11) asked\n");
        return;
    }
#endif
    Q_UNUSED(window)
    Q_UNUSED(local)
    Q_UNUSED(global)
    std::fprintf(stderr, "qeog one-bar spike: no window menu on %s in this build\n",
                 qPrintable(platform));
}

void installShadow(QWidget *window)
{
#ifdef QEOG_SPIKE_KWS
    // KWin draws these tiles outside the window; their look is ours. A soft fall-off from the
    // window's edge, without translucency in the window itself.
    constexpr int radius = 24;
    constexpr int strongest = 110;
    QImage image(2 * radius + 1, 2 * radius + 1, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < image.height(); y++) {
        for (int x = 0; x < image.width(); x++) {
            const qreal distance = std::hypot(qMax(0, qAbs(x - radius)), qMax(0, qAbs(y - radius)));
            const qreal fall = distance >= radius ? 0 : 1 - distance / radius;
            image.setPixel(x, y, qRgba(0, 0, 0, qRound(strongest * fall * fall)));
        }
    }
    const auto tile = [&image](int x, int y, int w, int h) {
        auto made = KWindowShadowTile::Ptr::create();
        made->setImage(image.copy(x, y, w, h));
        return made;
    };
    const int r = radius;
    auto *shadow = new KWindowShadow(window);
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
    const bool made = shadow->create();
    std::fprintf(stderr, "qeog one-bar spike: shadow %s\n", made ? "created" : "NOT created");
#else
    Q_UNUSED(window)
    std::fprintf(stderr, "qeog one-bar spike: no shadow in this build (KWindowSystem not found)\n");
#endif
}
} // namespace
