// THROWAWAY SPIKE: see onebarspike.h. Not designed, not tested; to be reverted.
#include "onebarspike.h"
#include "qvzoombar.h"

#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QEvent>
#include <QGuiApplication>
#include <QLabel>
#include <QMainWindow>
#include <QMouseEvent>
#include <QStyle>
#include <QToolButton>
#include <QWindow>
#include <cstdio>

namespace {
constexpr int edgeZone = 5;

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

    qApp->installEventFilter(filter);
}
