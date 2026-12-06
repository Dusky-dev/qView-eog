#include "qvfullscreentoolbar.h"
#include "actionmanager.h"
#include "mainwindow.h"
#include "qvapplication.h"
#include "qvgraphicsview.h"

#include <QAction>
#include <QEvent>
#include <QHBoxLayout>
#include <QMenu>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QTimer>
#include <QToolButton>

namespace {
// eog-window.c: EOG_WINDOW_FULLSCREEN_POPUP_THRESHOLD and EOG_WINDOW_FULLSCREEN_TIMEOUT; the
// revealer's default slide takes 250 ms.
constexpr int revealThreshold = 5;
constexpr int hideAfterMs = 2000;
constexpr int slideMs = 250;
} // namespace

QVFullscreenToolbar::QVFullscreenToolbar(QVGraphicsView *view, MainWindow *window,
                                         std::function<bool()> isSlideshowRunning)
    : QFrame(view), view(view), window(window), slideshowRunning(std::move(isSlideshowRunning))
{
    setObjectName("fullscreenToolbar");
    // A toolbar's own background, as GtkToolbar's.
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::Window);
    setFrameShape(QFrame::NoFrame);

    // Never shown: the clones' shortcuts stay with the window's own copies.
    holder = new QMenu(window);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(2);

    // fullscreen-toolbar.ui, in its order, with its tooltips. eog's gallery toggle is left out:
    // qtEog has no gallery.
    addButton("firstfile", "fullscreenFirst", "go-first", tr("First"),
              tr("Go to the first image of the gallery"));
    addButton("previousfile", "fullscreenPrevious", "go-previous", tr("Previous"),
              tr("Go to the previous image of the gallery"));
    addButton("nextfile", "fullscreenNext", "go-next", tr("Next"),
              tr("Go to the next image of the gallery"));
    addButton("lastfile", "fullscreenLast", "go-last", tr("Last"),
              tr("Go to the last image of the gallery"));
    addSeparator();
    addButton("zoomin", "fullscreenZoomIn", "zoom-in", tr("Zoom In"), tr("Enlarge the image"));
    addButton("zoomout", "fullscreenZoomOut", "zoom-out", tr("Zoom Out"), tr("Shrink the image"));
    addButton("actualsize", "fullscreenNormalSize", "zoom-original", tr("Normal Size"),
              tr("Show the image at its normal size"));
    bestFitButton = addButton("togglefit", "fullscreenBestFit", "zoom-fit-best", tr("Best Fit"),
                              tr("Fit the image to the window"));
    bestFitButton->setCheckable(true);
    addSeparator();
    addButton("rotateleft", "fullscreenRotateLeft", "object-rotate-left",
              tr("Rotate Counterclockwise"), tr("Rotate the image 90 degrees to the left"));
    addButton("rotateright", "fullscreenRotateRight", "object-rotate-right", tr("Rotate Clockwise"),
              tr("Rotate the image 90 degrees to the right"));
    addSeparator();
    // eog's pause toggle is pressed while no slideshow runs; releasing it starts one.
    pauseButton = addButton("slideshow", "fullscreenPause", "media-playback-pause", tr("Pause"),
                            tr("Pause or resume the slideshow"));
    pauseButton->setCheckable(true);

    layout->addStretch();
    auto *leave = new QToolButton(this);
    leave->setObjectName("fullscreenLeave");
    leave->setFocusPolicy(Qt::NoFocus);
    leave->setAutoRaise(true);
    leave->setToolTip(tr("Leave fullscreen mode"));
    leave->setText(tr("Leave Fullscreen"));
    const QIcon leaveIcon =
            QIcon::fromTheme("view-restore-symbolic", QIcon::fromTheme("view-restore"));
    if (!leaveIcon.isNull()) {
        leave->setIcon(leaveIcon);
        // is_important: the label shows beside the icon.
        leave->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    }
    connect(leave, &QToolButton::clicked, window, [window]() {
        if (window->windowState().testFlag(Qt::WindowFullScreen))
            window->toggleFullScreen();
    });
    layout->addWidget(leave);

    hideTimer = new QTimer(this);
    hideTimer->setObjectName("fullscreenHideTimer");
    hideTimer->setSingleShot(true);
    hideTimer->setInterval(hideAfterMs);
    connect(hideTimer, &QTimer::timeout, this, &QVFullscreenToolbar::timeout);

    slide = new QPropertyAnimation(this, "pos", this);
    slide->setDuration(slideMs);
    slide->setEasingCurve(QEasingCurve::OutCubic);
    connect(slide, &QPropertyAnimation::finished, this, [this]() {
        if (!revealed)
            hide();
    });

    connect(view, &QVGraphicsView::zoomLevelChanged, this, &QVFullscreenToolbar::updateToggles);
    connect(view, &QVGraphicsView::fileChanged, this, &QVFullscreenToolbar::updateToggles);

    hide();
    installEventFilter(this);
    view->viewport()->setMouseTracking(true);
    view->viewport()->installEventFilter(this);
}

QToolButton *QVFullscreenToolbar::addButton(const QString &key, const QString &name,
                                            const QString &iconName, const QString &text,
                                            const QString &toolTip)
{
    auto *button = new QToolButton(this);
    button->setObjectName(name);
    button->setFocusPolicy(Qt::NoFocus);
    button->setAutoRaise(true);
    button->setToolTip(toolTip);
    // eog's symbolic icon first, then the plain one, then the text.
    const QIcon icon = QIcon::fromTheme(iconName + "-symbolic", QIcon::fromTheme(iconName));
    if (icon.isNull())
        button->setText(text);
    else
        button->setIcon(icon);
    static_cast<QHBoxLayout *>(layout())->addWidget(button);

    QAction *action = qvApp->getActionManager().addCloneOfAction(holder, key);
    if (action) {
        button->setEnabled(action->isEnabled());
        connect(action, &QAction::changed, button,
                [button, action]() { button->setEnabled(action->isEnabled()); });
        connect(button, &QToolButton::clicked, this, [this, action]() {
            ActionManager::actionTriggered(action, window);
            updateToggles();
        });
    }
    return button;
}

void QVFullscreenToolbar::addSeparator()
{
    auto *line = new QFrame(this);
    line->setFrameShape(QFrame::VLine);
    line->setFrameShadow(QFrame::Sunken);
    static_cast<QHBoxLayout *>(layout())->addWidget(line);
}

void QVFullscreenToolbar::setFullscreen(bool isFullscreen)
{
    if (fullscreen == isFullscreen)
        return;
    fullscreen = isFullscreen;
    if (fullscreen) {
        // eog_window_run_fullscreen starts the timeout: the pointer goes after 2 s.
        restartTimeout();
        return;
    }
    // eog_window_stop_fullscreen: the popup goes at once, and the pointer comes back.
    hideTimer->stop();
    slide->stop();
    revealed = false;
    hovered = false;
    hide();
    setPointerHidden(false);
}

bool QVFullscreenToolbar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == this) {
        // eog connects the revealer's enter to fullscreen_leave_notify_cb: the timeout stops
        // while the pointer is on the toolbar.
        if (event->type() == QEvent::Enter) {
            hovered = true;
            hideTimer->stop();
        } else if (event->type() == QEvent::Leave) {
            hovered = false;
            if (revealed)
                restartTimeout();
        }
        return false;
    }

    if (event->type() == QEvent::Resize) {
        place();
    } else if (event->type() == QEvent::MouseMove && fullscreen) {
        // fullscreen_motion_notify_cb
        const auto *mouseEvent = static_cast<QMouseEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        const QPoint inView = view->viewport()->mapTo(view, mouseEvent->position().toPoint());
#else
        const QPoint inView = view->viewport()->mapTo(view, mouseEvent->pos());
#endif
        if (inView.y() < revealThreshold)
            reveal();
        else
            restartTimeout();
    } else if (event->type() == QEvent::Leave && fullscreen) {
        // fullscreen_leave_notify_cb
        hideTimer->stop();
    }
    return false;
}

void QVFullscreenToolbar::reveal()
{
    restartTimeout();
    if (revealed)
        return;
    revealed = true;
    updateToggles();
    place();
    show();
    raise();
    slide->stop();
    slide->setStartValue(pos());
    slide->setEndValue(QPoint(0, 0));
    slide->start();
}

void QVFullscreenToolbar::conceal()
{
    if (!revealed)
        return;
    revealed = false;
    slide->stop();
    slide->setStartValue(pos());
    slide->setEndValue(QPoint(0, -height()));
    slide->start();
}

void QVFullscreenToolbar::restartTimeout()
{
    // fullscreen_set_timeout: the pointer shows again until the timeout.
    setPointerHidden(false);
    if (!hovered)
        hideTimer->start(hideAfterMs);
}

void QVFullscreenToolbar::timeout()
{
    // fullscreen_timeout_cb: the popup goes and the pointer is hidden.
    if (hovered || !fullscreen)
        return;
    conceal();
    setPointerHidden(true);
}

void QVFullscreenToolbar::place()
{
    // Across the top of the view, as eog's revealer (valign start, halign fill).
    const int height = sizeHint().height();
    resize(view->width(), height);
    if (!revealed && slide->state() != QAbstractAnimation::Running)
        move(0, -height);
}

void QVFullscreenToolbar::updateToggles()
{
    bestFitButton->setChecked(view->isFitted());
    pauseButton->setChecked(!slideshowRunning());
}

void QVFullscreenToolbar::setPointerHidden(bool hidden)
{
    if (pointerHidden == hidden)
        return;
    pointerHidden = hidden;
    // eog_scroll_view_hide_cursor and _show_cursor.
    view->viewport()->setCursor(hidden ? Qt::BlankCursor : Qt::ArrowCursor);
}
