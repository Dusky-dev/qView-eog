#include "qvzoombar.h"
#include "qvapplication.h"
#include "qvgraphicsview.h"
#include "zoommath.h"

#include <QAction>
#include <QEvent>
#include <QFontMetrics>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>
#include <QHelpEvent>
#include <QToolButton>
#include <QToolTip>

namespace {
// eog_zoom_entry.c's zoom_levels: the free-zoom section of the zoom menu.
constexpr qreal menuLevels[] = {
    1.0 / 3.0, 1.0 / 2.0, 1.0, 1.0 / 0.75, 2.0, 5.0, 10.0, 15.0, 20.0
};

// A themed icon, or the text where the platform has no icon theme.
QToolButton *makeButton(QWidget *parent, const QString &name, const QString &iconName,
                        const QString &fallbackText, const QString &toolTip)
{
    auto *button = new QToolButton(parent);
    button->setObjectName(name);
    button->setFocusPolicy(Qt::NoFocus);
    button->setAutoRaise(true);
    button->setToolTip(toolTip);
    // eog's symbolic icon first, then the plain one.
    const QIcon icon = QIcon::fromTheme(iconName + "-symbolic", QIcon::fromTheme(iconName));
    if (icon.isNull())
        button->setText(fallbackText);
    else
        button->setIcon(icon);
    return button;
}
// A plain down chevron, like go-down-symbolic, for platforms without an icon theme.
QIcon chevronIcon(const QColor &color)
{
    QPixmap pixmap(16, 16);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolyline(QPolygonF({ QPointF(4, 6), QPointF(8, 10), QPointF(12, 6) }));
    return QIcon(pixmap);
}

// The title takes the space the controls leave, whatever its text: a long one is shortened,
// never pushes a button into the toolbar's overflow menu.
class TitleLabel : public QLabel
{
public:
    using QLabel::QLabel;
    QSize sizeHint() const override { return { 1, QLabel::sizeHint().height() }; }
    QSize minimumSizeHint() const override { return { 1, QLabel::minimumSizeHint().height() }; }
};

constexpr int titleMinimumWidth = 60;
} // namespace

QVZoomBar::QVZoomBar(QVGraphicsView *view, QWidget *parent) : QToolBar(parent), view(view)
{
    setObjectName("zoomBar");
    setMovable(false);
    setFloatable(false);
    // The menu bar is off by default, so nothing could bring a hidden bar back.
    toggleViewAction()->setVisible(false);
    setContextMenuPolicy(Qt::PreventContextMenu);

    // eog's zoom entry: zoom out, the value with its level menu, zoom in.
    auto *zoomOutButton = makeButton(this, "zoomOutButton", "zoom-out", QString::fromUtf8("−"),
                                     tr("Shrink the image"));
    connect(zoomOutButton, &QToolButton::clicked, view, &QVGraphicsView::zoomOutToPreviousLevel);
    addWidget(zoomOutButton);

    field = new QLineEdit(this);
    field->setObjectName("zoomField");
    field->setFocusPolicy(Qt::ClickFocus);
    field->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    field->setFixedWidth(field->fontMetrics().horizontalAdvance(QString(9, '0'))
                         + field->fontMetrics().height() * 2);
    field->installEventFilter(this);

    levelMenu = new QMenu(this);
    auto *bestFit = levelMenu->addAction(tr("Best fit"));
    bestFit->setCheckable(true);
    connect(bestFit, &QAction::triggered, view, &QVGraphicsView::toggleFit);
    levelMenu->addSeparator();
    for (const qreal level : menuLevels) {
        if (level > QVZoom::maxZoom)
            break;
        auto *action = levelMenu->addAction(QVZoom::formatPercent(level));
        connect(action, &QAction::triggered, view, [view, level]() {
            if (view->getCurrentFileDetails().isPixmapLoaded)
                view->setZoomLevel(level);
        });
    }
    // eog's toggle-zoom-fit is a stateful action: show whether the image is fitted now.
    connect(levelMenu, &QMenu::aboutToShow, this,
            [this, bestFit]() { bestFit->setChecked(this->view->isFitted()); });

    // eog's entry has go-down-symbolic as its secondary icon; without an icon theme, the
    // style's own down arrow.
    const QIcon dropIcon = QIcon::fromTheme(
            "go-down-symbolic",
            QIcon::fromTheme("go-down", chevronIcon(field->palette().color(QPalette::Text))));
    auto *dropAction = field->addAction(dropIcon, QLineEdit::TrailingPosition);
    dropAction->setObjectName("zoomMenuAction");
    connect(dropAction, &QAction::triggered, this,
            [this]() { levelMenu->popup(field->mapToGlobal(QPoint(0, field->height()))); });

    connect(field, &QLineEdit::returnPressed, this, [this]() {
        qreal zoom = 0;
        if (this->view->getCurrentFileDetails().isPixmapLoaded
            && QVZoom::parsePercent(field->text(), &zoom))
            this->view->setZoomLevel(zoom);
        setZoomLevel(this->view->getZoomLevel());
        this->view->setFocus();
    });
    connect(field, &QLineEdit::editingFinished, this,
            [this]() { setZoomLevel(this->view->getZoomLevel()); });
    addWidget(field);

    auto *zoomInButton = makeButton(this, "zoomInButton", "zoom-in", "+", tr("Enlarge the image"));
    connect(zoomInButton, &QToolButton::clicked, view, &QVGraphicsView::zoomInToNextLevel);
    addWidget(zoomInButton);

    auto *spacer = new QWidget(this);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    spacerAction = addWidget(spacer);

    // eog's title, in the spacer's place when the bar is the window's title bar.
    title = new TitleLabel(this);
    title->setObjectName("titleLabel");
    title->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    title->setAlignment(Qt::AlignCenter);
    // Presses reach the bar (moving the window).
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->installEventFilter(this);
    titleAction = addWidget(title);
    titleAction->setVisible(false);

    auto *fullscreenButton =
            makeButton(this, "fullscreenButton", "view-fullscreen", QString::fromUtf8("⛶"),
                       tr("Show the current image in fullscreen mode"));
    connect(fullscreenButton, &QToolButton::clicked, this, &QVZoomBar::fullscreenRequested);
    addWidget(fullscreenButton);

    // eog's gear menu (eog-gear-menu.ui), with the qView actions that exist.
    auto &actionManager = qvApp->getActionManager();
    menu = new QMenu(this);
    actionManager.addCloneOfAction(menu, "open");
    menu->addMenu(actionManager.buildOpenWithMenu(menu));
    menu->addSeparator();
    actionManager.addCloneOfAction(menu, "showfileinfo");
    menu->addSeparator();
    actionManager.addCloneOfAction(menu, "slideshow");
    menu->addSeparator();
    QMenu *showMenu = menu->addMenu(tr("Sho&w"));
    showMenu->setObjectName("showMenu");
    showMenu->menuAction()->setData("show");
    actionManager.addCloneOfAction(showMenu, "sidepane");
    menu->addSeparator();
    actionManager.addCloneOfAction(menu, "options");
    actionManager.addCloneOfAction(menu, "about");
    // The window holds every action's shortcut already; copies here would clash with them
    // (Qt then fires neither), as MainWindow avoids for its menu bar.
    for (QAction *action : ActionManager::getAllNestedActions(menu->actions()))
        action->setShortcutContext(Qt::WidgetShortcut);
    connect(menu, &QMenu::triggered, this, &QVZoomBar::menuActionTriggered);

    auto *gearButton =
            makeButton(this, "gearButton", "open-menu", QString::fromUtf8("⋮"), tr("Menu"));
    // Pop the menu up on click rather than with setMenu, which draws a menu arrow eog lacks.
    connect(gearButton, &QToolButton::clicked, this, [this, gearButton]() {
        const QPoint corner =
                gearButton->mapToGlobal(QPoint(gearButton->width(), gearButton->height()));
        menu->popup(corner - QPoint(menu->sizeHint().width(), 0));
    });
    addWidget(gearButton);

    const auto layout = windowButtonLayout();
    setWindowButtonLayout(layout.first, layout.second);

    zoomOut = zoomOutButton;
    zoomIn = zoomInButton;
    const auto updateEnabled = [this]() { setZoomLevel(this->view->getZoomLevel()); };
    connect(view, &QVGraphicsView::fileChanged, this, updateEnabled);
    connect(view, &QVGraphicsView::zoomLevelChanged, this, &QVZoomBar::setZoomLevel);
    updateEnabled();
}

QVZoomBar::~QVZoomBar()
{
    // The menu's clones are registered with the action manager; drop them before they go.
    qvApp->getActionManager().untrackClonedActions(menu);
}

QPair<QString, QString> QVZoomBar::windowButtonLayout()
{
    // Under Plasma, as KWin places its title bar buttons; elsewhere eog's (GNOME's default).
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
    if (!desktop.split(':').contains("KDE", Qt::CaseInsensitive))
        return { QString(), QStringLiteral("IAX") };
    const QString config = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, "kwinrc");
    return kwinButtonLayout(config);
}

QPair<QString, QString> QVZoomBar::kwinButtonLayout(const QString &kwinrcPath)
{
    // kwinrc's [org.kde.kdecoration2] ButtonsOnLeft and ButtonsOnRight, KWin's defaults "MS"
    // ("MSE" in current KWin; E, exclude from capture, has no button here either) and "HIAX". Only minimise (I), maximise (A) and close (X) have buttons here; the window
    // menu, all desktops, help, keep above/below, shade and spacers are left out.
    QString left = QStringLiteral("MS");
    QString right = QStringLiteral("HIAX");
    if (!kwinrcPath.isEmpty()) {
        QSettings kwinrc(kwinrcPath, QSettings::IniFormat);
        kwinrc.beginGroup("org.kde.kdecoration2");
        left = kwinrc.value("ButtonsOnLeft", left).toString();
        right = kwinrc.value("ButtonsOnRight", right).toString();
    }
    QString seen;
    const auto keep = [&seen](const QString &codes) {
        QString kept;
        for (const QChar code : codes) {
            if (QStringLiteral("IAX").contains(code) && !seen.contains(code)) {
                kept += code;
                seen += code;
            }
        }
        return kept;
    };
    // A button named on both sides goes where KWin's list names it first: the left.
    const QString keptLeft = keep(left);
    return { keptLeft, keep(right) };
}

void QVZoomBar::setWindowButtonLayout(const QString &left, const QString &right)
{
    // The old buttons go with their actions.
    for (QAction *action : qAsConst(windowActions)) {
        removeAction(action);
        delete action;
    }
    windowActions.clear();
    maximizeButton = nullptr;

    const auto makeWindowButton = [this](QChar code) -> QToolButton * {
        QToolButton *button = nullptr;
        if (code == 'I') {
            button = makeButton(this, "minimizeButton", "window-minimize", "_", tr("Minimize"));
            connect(button, &QToolButton::clicked, this, &QVZoomBar::minimizeRequested);
        } else if (code == 'A') {
            button = makeButton(this, "maximizeButton", "window-maximize", QString::fromUtf8("□"),
                                tr("Maximize"));
            connect(button, &QToolButton::clicked, this, &QVZoomBar::maximizeToggleRequested);
            maximizeButton = button;
        } else if (code == 'X') {
            button = makeButton(this, "closeButton", "window-close", QString::fromUtf8("×"),
                                tr("Close"));
            connect(button, &QToolButton::clicked, this, &QVZoomBar::closeRequested);
        }
        return button;
    };

    // Left: before the zoom controls, then a separator.
    QAction *first = actions().value(0);
    for (const QChar code : left) {
        if (QToolButton *button = makeWindowButton(code))
            windowActions << insertWidget(first, button);
    }
    if (!left.isEmpty())
        windowActions << insertSeparator(first);
    // Right: a separator after the menu, then the buttons.
    if (!right.isEmpty())
        windowActions << addSeparator();
    for (const QChar code : right) {
        if (QToolButton *button = makeWindowButton(code))
            windowActions << addWidget(button);
    }
    for (QAction *action : qAsConst(windowActions))
        action->setVisible(windowControls);
    if (maximizeButton)
        setMaximizedLook(maximizedLook);
}

void QVZoomBar::setWindowControls(bool on)
{
    windowControls = on;
    spacerAction->setVisible(!on);
    titleAction->setVisible(on);
    for (QAction *action : qAsConst(windowActions))
        action->setVisible(on);
}

void QVZoomBar::setTitle(const QString &text)
{
    fullTitle = text;
    updateTitleText();
}

void QVZoomBar::updateTitleText()
{
    const QString shown =
            title->fontMetrics().elidedText(fullTitle, Qt::ElideRight, title->width());
    title->setText(shown);
    title->setToolTip(shown == fullTitle ? QString() : fullTitle);
}

void QVZoomBar::setMaximizedLook(bool maximized)
{
    maximizedLook = maximized;
    if (!maximizeButton)
        return;
    const QString iconName = maximized ? "window-restore" : "window-maximize";
    const QIcon icon = QIcon::fromTheme(iconName + "-symbolic", QIcon::fromTheme(iconName));
    if (icon.isNull())
        maximizeButton->setText(maximized ? QString::fromUtf8("❐") : QString::fromUtf8("□"));
    else
        maximizeButton->setIcon(icon);
    maximizeButton->setToolTip(maximized ? tr("Restore") : tr("Maximize"));
}

int QVZoomBar::controlsMinimumWidth() const
{
    const QMargins layoutMargins = layout()->contentsMargins();
    const QMargins ownMargins = contentsMargins();
    int width =
            layoutMargins.left() + layoutMargins.right() + ownMargins.left() + ownMargins.right();
    int count = 0;
    const auto barActions = actions();
    for (QAction *action : barActions) {
        if (!action->isVisible())
            continue;
        QWidget *widget = widgetForAction(action);
        if (!widget)
            continue;
        // As a layout sizes it: the hint within the widget's own limits (the field is fixed).
        width += widget == title ? titleMinimumWidth
                                 : widget->sizeHint()
                                           .expandedTo(widget->minimumSize())
                                           .boundedTo(widget->maximumSize())
                                           .width();
        ++count;
    }
    return width + layout()->spacing() * qMax(0, count - 1);
}

void QVZoomBar::setZoomLevel(qreal level)
{
    const auto &details = view->getCurrentFileDetails();
    // As eog's view_zoom_changed_cb: zoom in is off at the maximum, zoom out at the minimum;
    // the entry is off only when both are (eog_zoom_entry_update_sensitivity).
    const bool loaded = details.isPixmapLoaded;
    zoomIn->setEnabled(loaded && level < QVZoom::maxZoom - QVZoom::epsilon);
    zoomOut->setEnabled(
            loaded && level > QVZoom::minimumZoomFor(details.loadedPixmapSize) + QVZoom::epsilon);
    field->setEnabled(zoomIn->isEnabled() || zoomOut->isEnabled());
    if (loaded)
        field->setText(QVZoom::formatPercent(level));
    else
        field->clear();
}

bool QVZoomBar::event(QEvent *event)
{
    // The title lets the mouse through (to move the window), so its tooltip is shown from here.
    if (event->type() == QEvent::ToolTip && title->isVisible()) {
        auto *help = static_cast<QHelpEvent *>(event);
        if (title->geometry().contains(help->pos()) && !title->toolTip().isEmpty()) {
            QToolTip::showText(help->globalPos(), title->toolTip(), this, title->geometry());
            return true;
        }
    }
    return QToolBar::event(event);
}

bool QVZoomBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == title && event->type() == QEvent::Resize)
        updateTitleText();
    // While typing, Escape belongs to the field, not to the window's Escape shortcut.
    if (watched == field && event->type() == QEvent::ShortcutOverride
        && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape
        && static_cast<QKeyEvent *>(event)->modifiers() == Qt::NoModifier) {
        event->accept();
        return true;
    }
    if (watched == field && event->type() == QEvent::KeyPress
        && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
        setZoomLevel(view->getZoomLevel());
        view->setFocus();
        return true;
    }
    return QToolBar::eventFilter(watched, event);
}
