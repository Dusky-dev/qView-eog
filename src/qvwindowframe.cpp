#include "qvwindowframe.h"
#include "qvapplication.h"
#include "qvwindowplatform.h"
#include "qvzoombar.h"

#include <QAbstractButton>
#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <QTimer>
#include <QWindow>

namespace {

Qt::CursorShape cursorFor(Qt::Edges edges)
{
    if (edges == (Qt::TopEdge | Qt::LeftEdge) || edges == (Qt::BottomEdge | Qt::RightEdge))
        return Qt::SizeFDiagCursor;
    if (edges == (Qt::TopEdge | Qt::RightEdge) || edges == (Qt::BottomEdge | Qt::LeftEdge))
        return Qt::SizeBDiagCursor;
    if (edges & (Qt::LeftEdge | Qt::RightEdge))
        return Qt::SizeHorCursor;
    if (edges & (Qt::TopEdge | Qt::BottomEdge))
        return Qt::SizeVerCursor;
    return Qt::ArrowCursor;
}

// A strip along one edge: shows the resize cursor and hands a press to the window manager.
class Grip : public QWidget
{
public:
    Grip(QWidget *window, const char *name) : QWidget(window), window(window)
    {
        setObjectName(name);
        setMouseTracking(true);
    }

protected:
    void mouseMoveEvent(QMouseEvent *event) override
    {
        setCursor(cursorFor(edgesUnder(event)));
        QWidget::mouseMoveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        const Qt::Edges edges = edgesUnder(event);
        if (event->button() != Qt::LeftButton || !edges || !window->windowHandle())
            return QWidget::mousePressEvent(event);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        window->windowHandle()->startSystemResize(edges);
#endif
        event->accept();
    }

private:
    Qt::Edges edgesUnder(QMouseEvent *event) const
    {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        const QPoint pos = event->position().toPoint();
#else
        const QPoint pos = event->pos();
#endif
        return QVWindowFrame::edgesAt(window->size(), mapTo(window, pos));
    }

    QWidget *window;
};

// The window's 1 px edge: under Plasma Breeze's (the title bar's frame colour mixed towards
// the text colour by the scheme's frame contrast), elsewhere lighter than the window on a dark
// theme, darker on a light one.
class Outline : public QWidget
{
public:
    Outline(QWidget *window, QVZoomBar *bar, qreal radius)
        : QWidget(window), bar(bar), radius(radius)
    {
        setObjectName("frameOutline");
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    QColor color() const
    {
        if (bar->hasKdeLook()) {
            const QVKdeLook::TitleBarColors &colors = bar->kdeColors();
            return QVKdeLook::mix(isActiveWindow() ? colors.activeFrame : colors.inactiveFrame,
                                  QApplication::palette().color(QPalette::Text),
                                  colors.frameContrast);
        }
        const QColor background = palette().color(QPalette::Window);
        return background.lightness() < 128 ? background.lighter(170) : background.darker(140);
    }

protected:
    void changeEvent(QEvent *event) override
    {
        if (event->type() == QEvent::ActivationChange)
            update();
        QWidget::changeEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        if (radius <= 0) {
            painter.fillRect(rect(), color());
            return;
        }
        // The window is see-through: outside the rounded corners its pixels are cleared (the
        // corner squares are all the mask lets this paint), then the edge is drawn round them.
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath outside;
        outside.addRect(rect());
        QPainterPath inside;
        inside.addRoundedRect(QRectF(rect()), radius, radius);
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.fillPath(outside.subtracted(inside), Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        painter.setPen(QPen(color(), 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5,
                                radius - 0.5);
    }

private:
    QVZoomBar *bar;
    qreal radius;
};

QPoint eventPos(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->position().toPoint();
#else
    return event->pos();
#endif
}

QPoint eventGlobalPos(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

} // namespace

bool QVWindowFrame::wanted()
{
    // The window manager moves and resizes the window: Qt 5.15 and later.
#if defined(Q_OS_LINUX) && QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    return !qvApp->getSettingsManager().getBool(SettingsManager::Setting::SystemTitleBar);
#else
    return false;
#endif
}

Qt::Edges QVWindowFrame::edgesAt(const QSize &windowSize, const QPoint &pos)
{
    const int w = windowSize.width();
    const int h = windowSize.height();
    if (pos.x() < 0 || pos.y() < 0 || pos.x() >= w || pos.y() >= h)
        return {};

    Qt::Edges edges;
    if (pos.x() < gripSize || pos.x() >= w - gripSize) {
        edges |= pos.x() < gripSize ? Qt::LeftEdge : Qt::RightEdge;
        if (pos.y() < cornerLength)
            edges |= Qt::TopEdge;
        else if (pos.y() >= h - cornerLength)
            edges |= Qt::BottomEdge;
    }
    if (pos.y() < gripSize || pos.y() >= h - gripSize) {
        edges |= pos.y() < gripSize ? Qt::TopEdge : Qt::BottomEdge;
        if (pos.x() < cornerLength)
            edges |= Qt::LeftEdge;
        else if (pos.x() >= w - cornerLength)
            edges |= Qt::RightEdge;
    }
    return edges;
}

QRegion QVWindowFrame::outlineMask(const QRect &rect, qreal cornerRadius)
{
    QRegion mask = QRegion(rect).subtracted(QRegion(rect.adjusted(1, 1, -1, -1)));
    if (cornerRadius > 0) {
        const int side = qCeil(cornerRadius) + 1;
        mask += QRect(rect.topLeft(), QSize(side, side));
        mask += QRect(rect.right() - side + 1, rect.top(), side, side);
        mask += QRect(rect.left(), rect.bottom() - side + 1, side, side);
        mask += QRect(rect.right() - side + 1, rect.bottom() - side + 1, side, side);
    }
    return mask;
}

QVWindowFrame::QVWindowFrame(QMainWindow *window, QVZoomBar *bar)
    : QObject(window), window(window), bar(bar)
{
    window->setWindowFlag(Qt::FramelessWindowHint);
    // Rounded corners need a window with an alpha channel: chosen before it is first shown.
    const bool seeThrough = QVWindowPlatform::canBeSeeThrough();
    if (seeThrough) {
        window->setAttribute(Qt::WA_TranslucentBackground);
        // Which stops it painting its background: what no child covers is filled as before.
        window->setAutoFillBackground(true);
    }

    bar->setWindowControls(true);
    // Breeze's rounded corners, or the hosted decoration's, as it draws them; else square.
    if (seeThrough) {
        radius = bar->usesBreeze() ? QVKdeLook::cornerRadius(bar->font())
                                   : bar->decorationCornerRadius();
    }
    bar->setTitle(window->windowTitle());
    connect(window, &QWidget::windowTitleChanged, bar, &QVZoomBar::setTitle);
    connect(bar, &QVZoomBar::minimizeRequested, window, &QWidget::showMinimized);
    connect(bar, &QVZoomBar::maximizeToggleRequested, this, &QVWindowFrame::toggleMaximized);
    connect(bar, &QVZoomBar::closeRequested, window, &QWidget::close);
    window->setMinimumWidth(bar->controlsMinimumWidth());

    for (const char *name : { "gripTop", "gripBottom", "gripLeft", "gripRight" })
        grips.append(new Grip(window, name));
    outline = new Outline(window, bar, radius);

    window->installEventFilter(this);
    bar->installEventFilter(this);
    updateFrame();
}

void QVWindowFrame::toggleMaximized()
{
    if (window->isMaximized())
        window->showNormal();
    else
        window->showMaximized();
}

void QVWindowFrame::updateFrame()
{
    const QRect r = window->rect();
    grips.at(0)->setGeometry(0, 0, r.width(), gripSize);
    grips.at(1)->setGeometry(0, r.height() - gripSize, r.width(), gripSize);
    grips.at(2)->setGeometry(0, 0, gripSize, r.height());
    grips.at(3)->setGeometry(r.width() - gripSize, 0, gripSize, r.height());
    outline->setGeometry(r);
    outline->setMask(outlineMask(r, radius));

    // Only a window in its normal state has edges to drag and show.
    const bool framed = !(window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen));
    outline->setVisible(framed);
    outline->raise();
    for (QWidget *grip : qAsConst(grips)) {
        grip->setVisible(framed);
        grip->raise();
    }
}

bool QVWindowFrame::isBarEmptySpace(const QPoint &barPos) const
{
    // A disabled control passes its clicks on to the bar: those aren't empty space.
    for (QWidget *child = bar->childAt(barPos); child && child != bar;
         child = child->parentWidget()) {
        if (qobject_cast<QAbstractButton *>(child) || qobject_cast<QLineEdit *>(child))
            return false;
    }
    return true;
}

bool QVWindowFrame::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == window) {
        switch (event->type()) {
        case QEvent::Resize:
            updateFrame();
            break;
        case QEvent::WindowStateChange: {
            updateFrame();
            bar->setMaximizedLook(window->isMaximized());
            const bool normal =
                    !(window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen));
            QVWindowPlatform::setShadow(window, normal, qCeil(radius), radius);
            break;
        }
        case QEvent::Show:
            if (!shownOnce) {
                shownOnce = true;
                // Once the window has its native surface.
                QTimer::singleShot(0, this, [this]() {
                    const bool normal =
                            !(window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen));
                    QVWindowPlatform::setShadow(window, normal, qCeil(radius), radius);
                });
            }
            break;
        default:
            break;
        }
        return false;
    }

    if (watched != bar)
        return false;

    switch (event->type()) {
    case QEvent::LayoutRequest:
    case QEvent::FontChange:
    case QEvent::StyleChange:
        // The buttons may have grown: never let them be pushed out of the bar.
        window->setMinimumWidth(bar->controlsMinimumWidth());
        return false;
    case QEvent::MouseButtonPress: {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (!isBarEmptySpace(eventPos(mouse)))
            return false;
        if (mouse->button() == Qt::LeftButton) {
            pressed = true;
            pressPos = eventPos(mouse);
            return true;
        }
        if (mouse->button() == Qt::RightButton) {
            // Now, while the press is the latest input event: Wayland needs its serial.
            QVWindowPlatform::showWindowMenu(window->windowHandle(),
                                             bar->mapTo(window, eventPos(mouse)),
                                             eventGlobalPos(mouse));
            return true;
        }
        return false;
    }
    case QEvent::MouseMove: {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (!pressed || !(mouse->buttons() & Qt::LeftButton))
            return false;
        if ((eventPos(mouse) - pressPos).manhattanLength() < QApplication::startDragDistance())
            return true;
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        // Started on movement, not on the press, so a double-click still reaches us.
        if (window->windowHandle() && window->windowHandle()->startSystemMove())
            pressed = false;
#endif
        return true;
    }
    case QEvent::MouseButtonRelease:
        if (!pressed)
            return false;
        pressed = false;
        return true;
    case QEvent::MouseButtonDblClick: {
        auto *mouse = static_cast<QMouseEvent *>(event);
        // From a disabled control: it stops here (the window would toggle fullscreen).
        if (!isBarEmptySpace(eventPos(mouse)))
            return true;
        if (mouse->button() != Qt::LeftButton)
            return false;
        toggleMaximized();
        return true;
    }
    default:
        return false;
    }
}
