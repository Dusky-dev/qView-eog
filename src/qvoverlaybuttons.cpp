#include "qvoverlaybuttons.h"
#include "actionmanager.h"
#include "mainwindow.h"
#include "qvapplication.h"
#include "qvgraphicsview.h"

#include <QAction>
#include <QEvent>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>

namespace {
// eog_scroll_view.c: OVERLAY_FADE_OUT_TIMEOUT_MS and OVERLAY_REVEAL_ANIM_TIME, and the 12 px
// margins of its revealers.
constexpr int hideAfterMs = 2000;
constexpr int fadeMs = 1000;
constexpr int margin = 12;
// Measured from eog 50.4 (Adwaita's OSD buttons): 44 x 40, near-black at about 93% opacity,
// 5 px corners, light icons.
constexpr QSize buttonSize(44, 40);
constexpr qreal cornerRadius = 5.0;
const QColor background(37, 37, 37, 237);
const QColor hoverBackground(58, 58, 58, 237);
const QColor pressedBackground(26, 26, 26, 237);
const QColor iconColor(238, 238, 236);

enum Kind { previous, next, rotateLeft, rotateRight };

// Draws its own background and icon, so it looks the same with any style or icon theme (and
// in the AppImage), and fades with one opacity value.
class OverlayButton : public QToolButton
{
public:
    OverlayButton(QWidget *parent, Kind kind) : QToolButton(parent), kind(kind)
    {
        setFixedSize(buttonSize);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::ArrowCursor);
        setAttribute(Qt::WA_Hover);
    }

    qreal opacity = 0.0;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(opacity);

        // The rotate pair is joined, like GTK's linked box: square inner corners.
        const QRectF box(rect());
        QPainterPath shape;
        shape.addRoundedRect(box, cornerRadius, cornerRadius);
        if (kind == rotateLeft)
            shape.addRect(box.adjusted(box.width() / 2, 0, 0, 0));
        else if (kind == rotateRight)
            shape.addRect(box.adjusted(0, 0, -box.width() / 2, 0));
        shape.setFillRule(Qt::WindingFill);
        QColor fill = background;
        if (isEnabled() && isDown())
            fill = pressedBackground;
        else if (isEnabled() && underMouse())
            fill = hoverBackground;
        painter.fillPath(shape.simplified(), fill);

        // A 16 px symbolic icon in the middle, drawn as lines so it stays sharp when scaled.
        painter.translate((width() - 16) / 2.0, (height() - 16) / 2.0);
        QColor ink = iconColor;
        if (!isEnabled())
            ink.setAlphaF(0.4);
        painter.setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        switch (kind) {
        case previous:
            painter.drawLine(QPointF(13, 8), QPointF(3, 8));
            painter.drawPolyline(
                    QPolygonF({ QPointF(7.5, 3.5), QPointF(3, 8), QPointF(7.5, 12.5) }));
            break;
        case next:
            painter.drawLine(QPointF(3, 8), QPointF(13, 8));
            painter.drawPolyline(
                    QPolygonF({ QPointF(8.5, 3.5), QPointF(13, 8), QPointF(8.5, 12.5) }));
            break;
        case rotateLeft:
        case rotateRight: {
            if (kind == rotateRight) {
                painter.translate(16, 0);
                painter.scale(-1, 1);
            }
            // An open circle from its top round to the left, with the arrow at the top.
            const QRectF circle(2.5, 3.5, 11, 11);
            QPainterPath arc;
            arc.arcMoveTo(circle, 90);
            arc.arcTo(circle, 90, -270);
            painter.drawPath(arc);
            painter.drawPolyline(QPolygonF({ QPointF(10, 1), QPointF(7, 3.5), QPointF(10, 6) }));
            break;
        }
        }
    }

private:
    Kind kind;
};
} // namespace

QVOverlayButtons::QVOverlayButtons(QVGraphicsView *view, MainWindow *window)
    : QObject(window), view(view), window(window)
{
    // Never shown: the clones' shortcuts stay with the window's own copies.
    holder = new QMenu(window);

    previousButton = addButton("previousfile", "overlayPrevious", previous,
                               tr("Go to the previous image of the gallery"));
    nextButton =
            addButton("nextfile", "overlayNext", next, tr("Go to the next image of the gallery"));
    rotateLeftButton = addButton("rotateleft", "overlayRotateLeft", rotateLeft,
                                 tr("Rotate the image 90 degrees to the left"));
    rotateRightButton = addButton("rotateright", "overlayRotateRight", rotateRight,
                                  tr("Rotate the image 90 degrees to the right"));

    hideTimer = new QTimer(this);
    hideTimer->setObjectName("overlayHideTimer");
    hideTimer->setSingleShot(true);
    hideTimer->setInterval(hideAfterMs);
    connect(hideTimer, &QTimer::timeout, this, &QVOverlayButtons::hideTimeout);

    fade = new QVariantAnimation(this);
    fade->setDuration(fadeMs);
    connect(fade, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) { setOpacity(value.toReal()); });
    connect(fade, &QVariantAnimation::finished, this, [this]() {
        if (!shown) {
            for (QToolButton *button : std::as_const(buttons))
                button->hide();
        }
    });

    // Plain pointer moves (no button held) reach the viewport only with tracking on.
    view->viewport()->setMouseTracking(true);
    view->viewport()->installEventFilter(this);
}

QToolButton *QVOverlayButtons::addButton(const QString &key, const QString &name, int kind,
                                         const QString &toolTip)
{
    auto *button = new OverlayButton(view, static_cast<Kind>(kind));
    button->setObjectName(name);
    button->setToolTip(toolTip);
    button->hide();
    button->installEventFilter(this);
    buttons.append(button);

    QAction *action = qvApp->getActionManager().addCloneOfAction(holder, key);
    if (action) {
        button->setEnabled(action->isEnabled());
        connect(action, &QAction::changed, button,
                [button, action]() { button->setEnabled(action->isEnabled()); });
        connect(button, &QToolButton::clicked, this,
                [this, action]() { ActionManager::actionTriggered(action, window); });
    }
    return button;
}

bool QVOverlayButtons::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == view->viewport()) {
        if (event->type() == QEvent::MouseMove)
            reveal();
        else if (event->type() == QEvent::Resize)
            place();
        return false;
    }

    // eog's _enter_overlay_event_cb: the pointer on a button keeps them.
    if (event->type() == QEvent::Enter) {
        hovered = true;
        hideTimer->stop();
    } else if (event->type() == QEvent::Leave) {
        hovered = false;
        if (shown) {
            sinceLastMove.start();
            hideTimer->start(hideAfterMs);
        }
    }
    return false;
}

void QVOverlayButtons::reveal()
{
    sinceLastMove.start();
    if (shown) {
        // Restarted from the timeout rather than on every move.
        if (!hovered && !hideTimer->isActive())
            hideTimer->start(hideAfterMs);
        return;
    }
    shown = true;
    place();
    for (QToolButton *button : std::as_const(buttons)) {
        button->show();
        button->raise();
    }
    fade->stop();
    fade->setStartValue(static_cast<OverlayButton *>(nextButton)->opacity);
    fade->setEndValue(1.0);
    fade->start();
    if (!hovered)
        hideTimer->start(hideAfterMs);
}

void QVOverlayButtons::hideTimeout()
{
    if (hovered)
        return;
    const qint64 remaining = hideAfterMs - sinceLastMove.elapsed();
    if (remaining > 0) {
        hideTimer->start(int(remaining));
        return;
    }
    shown = false;
    fade->stop();
    fade->setStartValue(static_cast<OverlayButton *>(nextButton)->opacity);
    fade->setEndValue(0.0);
    fade->start();
}

void QVOverlayButtons::setOpacity(qreal opacity)
{
    for (QToolButton *button : std::as_const(buttons)) {
        static_cast<OverlayButton *>(button)->opacity = opacity;
        button->update();
    }
}

void QVOverlayButtons::place()
{
    // Children of the view, not of its viewport: scrolling the image never moves them.
    const QRect area = view->viewport()->geometry();
    const int middleY = area.top() + (area.height() - buttonSize.height()) / 2;
    previousButton->move(area.left() + margin, middleY);
    nextButton->move(area.right() + 1 - margin - buttonSize.width(), middleY);
    const int pairLeft = area.left() + (area.width() - 2 * buttonSize.width()) / 2;
    const int pairTop = area.bottom() + 1 - margin - buttonSize.height();
    rotateLeftButton->move(pairLeft, pairTop);
    rotateRightButton->move(pairLeft + buttonSize.width(), pairTop);
}
