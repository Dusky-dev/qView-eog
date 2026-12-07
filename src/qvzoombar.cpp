#include "qvzoombar.h"
#include "qvapplication.h"
#include "qvgraphicsview.h"
#include "zoommath.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QFontMetrics>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QLoggingCategory>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QtMath>
#include <QHelpEvent>
#include <QToolButton>
#include <QToolTip>

Q_LOGGING_CATEGORY(lcDecoration, "qteog.decoration", QtWarningMsg)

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
    // eog's header bar icons are GTK_ICON_SIZE_BUTTON, 16 px; a widget in a toolbar doesn't
    // follow the toolbar's icon size, so each button is set.
    button->setIconSize(QSize(16, 16));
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

// A window button drawn as Breeze draws its own (breezebutton.cpp, Button::drawIcon): the
// symbol in the title bar's text colour; on hover a round backdrop in that colour with the
// symbol in the bar's colour, red behind the close button; darker while pressed. Breeze's fade
// in and out is left out.
class BreezeButton : public QToolButton
{
public:
    enum Kind { Minimize, Maximize, Close };

    BreezeButton(QWidget *parent, Kind kind, const QColor &negative)
        : QToolButton(parent), kind(kind), negative(negative)
    {
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::NoFocus);
    }

    void setMaximized(bool on)
    {
        maximized = on;
        update();
    }

    QSize sizeHint() const override
    {
        const int size = QVKdeLook::buttonSize(font());
        return { size, size };
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const QColor bar = palette().color(QPalette::Window);
        const QColor text = palette().color(QPalette::WindowText);
        QColor backdrop;
        QColor symbol = text;
        if (isDown()) {
            backdrop = kind == Close ? negative.darker() : QVKdeLook::mix(bar, text, 0.3);
            symbol = bar;
        } else if (underMouse() && isEnabled()) {
            backdrop = kind == Close ? (isActiveWindow() ? negative.lighter() : negative) : text;
            symbol = bar;
        }

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        // Breeze's units: the button is 20 wide, the drawing fills (0, 0, 18, 18) inside it.
        const QSizeF size = this->size();
        const qreal side = qMin(size.width(), size.height());
        painter.translate((size.width() - side) / 2, (size.height() - side) / 2);
        painter.scale(side / 20, side / 20);
        painter.translate(1, 1);

        if (backdrop.isValid()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(backdrop);
            painter.drawEllipse(QRectF(0, 0, 18, 18));
        }

        QPen pen(symbol);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::MiterJoin);
        pen.setWidthF(1.01 * qMax(1.0, 20 / side));
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        switch (kind) {
        case Close:
            painter.drawLine(QPointF(5, 5), QPointF(13, 13));
            painter.drawLine(QPointF(13, 5), QPointF(5, 13));
            break;
        case Maximize:
            if (maximized) {
                pen.setJoinStyle(Qt::RoundJoin);
                painter.setPen(pen);
                painter.drawPolygon(QPolygonF(
                        { QPointF(4, 9), QPointF(9, 4), QPointF(14, 9), QPointF(9, 14) }));
            } else {
                painter.drawPolyline(QPolygonF({ QPointF(4, 11), QPointF(9, 6), QPointF(14, 11) }));
            }
            break;
        case Minimize:
            painter.drawPolyline(QPolygonF({ QPointF(4, 7), QPointF(9, 12), QPointF(14, 7) }));
            break;
        }
    }

private:
    Kind kind;
    QColor negative;
    bool maximized = false;
};

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
// Over one of the decoration's button groups: the pointer goes to the decoration (hover, then
// presses and releases a button takes); what no button takes goes on to the bar, which moves
// the window from it.
class DecorationArea : public QWidget
{
public:
    DecorationArea(QWidget *bar, QVDecorationHost *host, const char *name)
        : QWidget(bar), host(host)
    {
        setObjectName(name);
        setMouseTracking(true);
    }

    // The group's rectangle in the strip; the area spans the bar's height over it.
    void setButtons(const QRect &strip) { buttons = strip; }

protected:
    bool event(QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::Enter: {
            const QPointF pos = static_cast<QEnterEvent *>(event)->position();
            hover(QEvent::HoverEnter, pos);
            hover(QEvent::HoverMove, pos);
            return true;
        }
        case QEvent::Leave:
            hover(QEvent::HoverLeave, QPointF(-1, -1));
            return true;
        case QEvent::MouseMove:
            if (static_cast<QMouseEvent *>(event)->buttons() == Qt::NoButton) {
                hover(QEvent::HoverMove, static_cast<QMouseEvent *>(event)->position());
                return true;
            }
            return mouse(static_cast<QMouseEvent *>(event), event->type());
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
            return mouse(static_cast<QMouseEvent *>(event), event->type());
        case QEvent::MouseButtonDblClick:
            // A quick second click on a button is a click, not the bar's double-click.
            return mouse(static_cast<QMouseEvent *>(event), QEvent::MouseButtonPress);
        default:
            return QWidget::event(event);
        }
    }

private:
    // Across, as drawn; up and down, into the group, so the bar's whole height (its top row
    // when maximised too) reaches the buttons.
    QPointF toStrip(const QPointF &pos) const
    {
        const qreal y = buttons.top() + pos.y() * buttons.height() / qMax(1, height());
        return QPointF(buttons.left() + pos.x(), qBound<qreal>(buttons.top(), y, buttons.bottom()));
    }

    void hover(QEvent::Type type, const QPointF &pos)
    {
        const QPointF strip = type == QEvent::HoverLeave ? pos : toStrip(pos);
        QHoverEvent hover(type, strip, mapToGlobal(pos), strip);
        host->sendEvent(&hover);
    }

    bool mouse(QMouseEvent *event, QEvent::Type type)
    {
        QMouseEvent moved(type, toStrip(event->position()), event->globalPosition(),
                          event->button(), event->buttons(), event->modifiers());
        moved.setAccepted(false);
        host->sendEvent(&moved);
        if (moved.isAccepted()) {
            event->accept();
            return true;
        }
        // On to the bar.
        event->ignore();
        return false;
    }

    QVDecorationHost *host;
    QRect buttons;
};
#endif

// WCAG's contrast ratio of two colours.
qreal contrast(const QColor &a, const QColor &b)
{
    const auto luminance = [](const QColor &color) {
        const auto channel = [](qreal c) {
            return c <= 0.03928 ? c / 12.92 : qPow((c + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF())
                + 0.0722 * channel(color.blueF());
    };
    const qreal la = luminance(a);
    const qreal lb = luminance(b);
    return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
}
} // namespace

QVZoomBar::QVZoomBar(QVGraphicsView *view, QWidget *parent) : QToolBar(parent), view(view)
{
    setObjectName("zoomBar");
    setMovable(false);
    setFloatable(false);
    // The menu bar is off by default, so nothing could bring a hidden bar back.
    toggleViewAction()->setVisible(false);
    setContextMenuPolicy(Qt::PreventContextMenu);
    setIconSize(QSize(16, 16));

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
    // eog's "Image Properties": the side pane, not qView's file info dialog (that one is the
    // pane's Show Details).
    actionManager.addCloneOfAction(menu, "properties")->setText(tr("Image Prope&rties"));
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
    if (QVKdeLook::isPlasma()) {
        const QVKdeLook::TitleBarColors colors = QVKdeLook::titleBarColors(
                QVKdeLook::configFiles("kdeglobals"), QApplication::palette(this));
        decorationConfig = QVKdeLook::decorationConfig(QVKdeLook::configFiles("kwinrc"), colors);
        buttonsLeft = layout.first;
        buttonsRight = layout.second;
        setKdeLook(colors);
    } else {
        setWindowButtonLayout(layout.first, layout.second);
    }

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
    if (!QVKdeLook::isPlasma())
        return { QString(), QStringLiteral("IAX") };
    return kwinButtonLayout(QVKdeLook::configFiles("kwinrc"));
}

QPair<QString, QString> QVZoomBar::kwinButtonLayout(const QStringList &kwinrc)
{
    // kwinrc's [org.kde.kdecoration2] ButtonsOnLeft and ButtonsOnRight, KWin's defaults "MS"
    // ("MSE" in current KWin) and "HIAX". Only minimise (I), maximise (A) and close (X) have
    // buttons here; the window menu, all desktops, help, keep above/below, shade, exclude
    // from capture and spacers are left out.
    QString left = QStringLiteral("MS");
    QString right = QStringLiteral("HIAX");
    const auto group = QVKdeLook::readKConfig(kwinrc).value("org.kde.kdecoration2");
    left = group.value("ButtonsOnLeft", left);
    right = group.value("ButtonsOnRight", right);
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

bool QVZoomBar::usesBreeze() const
{
    return !QVKdeLook::isPlasma() || decorationConfig.library == QLatin1String("org.kde.breeze");
}

QRect QVZoomBar::stripButtonsRect(bool left) const
{
    if (!decorated())
        return QRect();
    const QRectF rect = left ? decoration->leftButtons() : decoration->rightButtons();
    return rect.isEmpty() ? QRect() : rect.toAlignedRect();
}

qreal QVZoomBar::decorationCornerRadius() const
{
    return decorated() ? cornerRadius : 0;
}

QRect QVZoomBar::decorationButtonsRect(bool left) const
{
    return stripButtonsRect(left).translated(0, decorationOffset());
}

int QVZoomBar::stripHeight() const
{
    return decorated() ? qCeil(decoration->stripHeight()) : 0;
}

int QVZoomBar::decoratedHeight() const
{
    // The strip, or the toolbar's own height where that is more (a short strip, a large style;
    // a style may draw a squeezed field flat): the strip is then stretched to the bar and its
    // buttons centred in it.
    return qMax(stripHeight(), QToolBar::sizeHint().height());
}

int QVZoomBar::decorationOffset() const
{
    return decorated() ? (decoratedHeight() - stripHeight()) / 2 : 0;
}

QSize QVZoomBar::sizeHint() const
{
    QSize hint = QToolBar::sizeHint();
    if (decorated())
        hint.setHeight(decoratedHeight());
    return hint;
}

void QVZoomBar::loadDecoration()
{
    decorationTried = true;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // The module is built for Qt 6 only.
    return;
#else
    if (!QVKdeLook::isPlasma())
        return;
    // QT_LOGGING_RULES=qteog.decoration=true tells why the bar has, or hasn't, the decoration.
    qCDebug(lcDecoration) << "kwinrc files" << QVKdeLook::configFiles("kwinrc") << "library"
                          << decorationConfig.library << "theme" << decorationConfig.theme;
    std::unique_ptr<QVDecorationHost> host(QVKdeLook::createDecorationHost());
    if (!host) {
        qCDebug(lcDecoration) << "no decoration module: the bar keeps its own buttons";
        return;
    }
    QVDecorationConfig config = decorationConfig;
    config.buttonsLeft = buttonsLeft;
    config.buttonsRight = buttonsRight;
    config.alphaChannelSupported = window()->testAttribute(Qt::WA_TranslucentBackground);
    host->setWindow(qMax(width(), 400), isActiveWindow(), maximizedLook, devicePixelRatioF());
    if (!host->load(config)) {
        qCDebug(lcDecoration) << "the decoration didn't load, or has no buttons: the bar keeps"
                              << "its own";
        return;
    }
    cornerRadius = host->cornerRadius();
    qCDebug(lcDecoration) << "hosted: title strip" << host->stripHeight() << "px, corner radius"
                          << cornerRadius << "px";
    host->setWindow(qMax(width(), 400), isActiveWindow(), maximizedLook, devicePixelRatioF());

    decoration = std::move(host);
    const QPointer<QVZoomBar> bar(this);
    decoration->repaintNeeded = [bar]() {
        if (bar)
            bar->update();
    };
    decoration->geometryChanged = [bar]() {
        if (bar)
            bar->updateDecorationGeometry();
    };
    decoration->closeRequested = [bar]() {
        if (bar)
            emit bar->closeRequested();
    };
    decoration->minimizeRequested = [bar]() {
        if (bar)
            emit bar->minimizeRequested();
    };
    decoration->maximizeToggleRequested = [bar]() {
        if (bar)
            emit bar->maximizeToggleRequested();
    };
    decorationLeft = new DecorationArea(this, decoration.get(), "decorationButtonsLeft");
    decorationRight = new DecorationArea(this, decoration.get(), "decorationButtonsRight");
#endif
}

void QVZoomBar::updateDecorationWindow()
{
    if (!decoration)
        return;
    decoration->setWindow(qMax(width(), 1), isActiveWindow(), maximizedLook, devicePixelRatioF());
    update();
}

void QVZoomBar::updateDecorationGeometry()
{
    if (!decorated()) {
        setMinimumHeight(0);
        setMaximumHeight(QWIDGETSIZE_MAX);
        field->setMaximumHeight(QWIDGETSIZE_MAX);
        if (decorationLeft) {
            decorationLeft->hide();
            decorationRight->hide();
        }
        return;
    }
    // The bar is the strip (stretched where it is the shorter), its controls fitted in it.
    const int height = decoratedHeight();
    setFixedHeight(height);
    field->setMaximumHeight(height - 2);
    for (QToolButton *button : findChildren<QToolButton *>())
        button->setMaximumHeight(height);
    const QRect left = stripButtonsRect(true);
    const QRect right = stripButtonsRect(false);
    if (spacerLeft)
        spacerLeft->setFixedWidth(left.isEmpty() ? 0 : left.right() + 1);
    if (spacerRight)
        spacerRight->setFixedWidth(right.isEmpty() ? 0 : qMax(0, width() - right.left()));
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const auto place = [height](QWidget *area, const QRect &buttons) {
        static_cast<DecorationArea *>(area)->setButtons(buttons);
        area->setGeometry(buttons.left(), 0, buttons.width(), height);
        area->setVisible(!buttons.isEmpty());
        area->raise();
    };
    place(decorationLeft, left);
    place(decorationRight, right);
#endif
    if (!stripColor.isValid() && width() > 1)
        updateDecorationColors();
}

void QVZoomBar::updateDecorationColors()
{
    // The API has no text colour: the strip's colour between the button groups is read back,
    // and the scheme's title bar text kept where it stands out on it, else white or black.
    const QImage image = renderStrip(1);
    const QRect left = stripButtonsRect(true);
    const QRect right = stripButtonsRect(false);
    const int x =
            ((left.isEmpty() ? 0 : left.right()) + (right.isEmpty() ? width() : right.left())) / 2;
    stripColor = image.pixelColor(qBound(0, x, image.width() - 1), image.height() / 2);
    stripColor.setAlpha(255);

    const QColor light(Qt::white);
    const QColor dark(Qt::black);
    const QColor plain = contrast(light, stripColor) > contrast(dark, stripColor) ? light : dark;
    const QColor active = contrast(titleBarColors.activeForeground, stripColor) >= 3
            ? titleBarColors.activeForeground
            : plain;
    const QColor inactive = contrast(titleBarColors.inactiveForeground, stripColor) >= 3
            ? titleBarColors.inactiveForeground
            : QVKdeLook::mix(active, stripColor, 0.4);
    QPalette palette = this->palette();
    for (const auto role : { QPalette::WindowText, QPalette::ButtonText }) {
        palette.setColor(QPalette::Active, role, active);
        palette.setColor(QPalette::Inactive, role, inactive);
        palette.setColor(QPalette::Disabled, role, QVKdeLook::mix(active, stripColor, 0.5));
    }
    for (const auto role : { QPalette::Window, QPalette::Button })
        for (const auto group : { QPalette::Active, QPalette::Inactive, QPalette::Disabled })
            palette.setColor(group, role, stripColor);
    setPalette(palette);
}

void QVZoomBar::paintEvent(QPaintEvent *event)
{
    if (!decorated()) {
        QToolBar::paintEvent(event);
        return;
    }
    QPainter painter(this);
    const int strip = stripHeight();
    if (height() <= strip) {
        painter.fillRect(rect(),
                         stripColor.isValid() ? stripColor : titleBarColors.activeBackground);
        decoration->paint(&painter);
        return;
    }
    // A strip shorter than the bar: its top half drawn as it is at the top, its bottom half at
    // the bottom and its middle row stretched between them (its corners and edge lines kept
    // as drawn: stretched, a rounded corner pokes out of the window's), each button group drawn
    // over it as it is, centred, on its neighbouring column of the strip drawn the same way.
    const qreal dpr = devicePixelRatioF();
    const QImage image = renderStrip(dpr);
    const auto source = [dpr](const QRect &rect) {
        return QRectF(rect.x() * dpr, rect.y() * dpr, rect.width() * dpr, rect.height() * dpr);
    };
    const int top = strip / 2;
    const auto drawStrip = [&](const QRectF &target, int x, int width) {
        painter.drawImage(QRectF(target.x(), 0, target.width(), top), image,
                          source(QRect(x, 0, width, top)));
        painter.drawImage(QRectF(target.x(), top, target.width(), height() - strip + 1), image,
                          source(QRect(x, top, width, 1)));
        painter.drawImage(QRectF(target.x(), height() - (strip - top), target.width(), strip - top),
                          image, source(QRect(x, top, width, strip - top)));
    };
    drawStrip(QRectF(0, 0, width(), height()), 0, width());
    const int offset = decorationOffset();
    for (const bool left : { true, false }) {
        const QRect buttons = stripButtonsRect(left);
        if (buttons.isEmpty())
            continue;
        int column = left ? buttons.right() + 1 : buttons.left() - 1;
        if (column < 0 || column >= width())
            column = left ? buttons.left() - 1 : buttons.right() + 1;
        column = qBound(0, column, width() - 1);
        drawStrip(QRectF(buttons.left(), 0, buttons.width(), height()), column, 1);
        // At a fractional scale the group's top and bottom device rows are its artwork's
        // blended edges, which belong under the window's edge: left out.
        QRectF target(buttons.translated(0, offset));
        QRectF from = source(buttons);
        if (!qFuzzyCompare(dpr, qRound(dpr))) {
            target.adjust(0, 1 / dpr, 0, -1 / dpr);
            from.adjust(0, 1, 0, -1);
        }
        // The group may reach into the window's rounded corner, which isn't drawn again lower
        // down: there the group's row below the corner is stretched up instead.
        const int corner = qCeil(cornerRadius) + 1;
        const QRect corners[] = { QRect(0, offset, corner, corner),
                                  QRect(width() - corner, offset, corner, corner) };
        QRegion clip(rect());
        for (const QRect &box : corners)
            clip -= box;
        painter.save();
        painter.setClipRegion(clip);
        painter.drawImage(target, image, from);
        painter.restore();
        for (const QRect &box : corners) {
            const QRect part = box & buttons.translated(0, offset);
            if (!part.isEmpty())
                painter.drawImage(
                        QRectF(part), image,
                        source(QRect(part.x(), part.bottom() + 1 - offset, part.width(), 1)));
        }
    }
}

QImage QVZoomBar::renderStrip(qreal devicePixelRatio) const
{
    QImage image(qCeil(qMax(width(), 1) * devicePixelRatio),
                 qCeil(qMax(stripHeight(), 1) * devicePixelRatio),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(devicePixelRatio);
    image.fill(titleBarColors.activeBackground);
    QPainter painter(&image);
    decoration->paint(&painter);
    return image;
}

void QVZoomBar::resizeEvent(QResizeEvent *event)
{
    QToolBar::resizeEvent(event);
    if (decorated()) {
        updateDecorationWindow();
        updateDecorationGeometry();
    }
}

void QVZoomBar::changeEvent(QEvent *event)
{
    QToolBar::changeEvent(event);
    if (event->type() == QEvent::ActivationChange)
        updateDecorationWindow();
}

void QVZoomBar::setKdeLook(const QVKdeLook::TitleBarColors &colors)
{
    kdeLook = true;
    titleBarColors = colors;
    // The bar, its title and its symbols take the title bar's colours; an inactive window its
    // inactive ones. The zoom field keeps its own (base) colours.
    QPalette palette = QApplication::palette(this);
    for (const auto role : { QPalette::Window, QPalette::Button }) {
        palette.setColor(QPalette::Active, role, colors.activeBackground);
        palette.setColor(QPalette::Inactive, role, colors.inactiveBackground);
        palette.setColor(QPalette::Disabled, role, colors.activeBackground);
    }
    for (const auto role : { QPalette::WindowText, QPalette::ButtonText }) {
        palette.setColor(QPalette::Active, role, colors.activeForeground);
        palette.setColor(QPalette::Inactive, role, colors.inactiveForeground);
        palette.setColor(QPalette::Disabled, role,
                         QVKdeLook::mix(colors.activeForeground, colors.activeBackground, 0.5));
    }
    setPalette(palette);
    setAutoFillBackground(true);
    // Breeze's buttons in place of the themed icons.
    setWindowButtonLayout(buttonsLeft, buttonsRight);
}

void QVZoomBar::setWindowButtonLayout(const QString &left, const QString &right)
{
    buttonsLeft = left;
    buttonsRight = right;
    // The old buttons go with their actions.
    for (QAction *action : qAsConst(windowActions)) {
        removeAction(action);
        delete action;
    }
    windowActions.clear();
    maximizeButton = nullptr;
    spacerLeft = nullptr;
    spacerRight = nullptr;

    // The hosted decoration draws its own buttons: the bar keeps room for them.
    if (decorated()) {
        QAction *first = actions().value(0);
        if (!left.isEmpty()) {
            spacerLeft = new QWidget(this);
            spacerLeft->setObjectName("decorationSpacerLeft");
            windowActions << insertWidget(first, spacerLeft);
        }
        if (!right.isEmpty()) {
            spacerRight = new QWidget(this);
            spacerRight->setObjectName("decorationSpacerRight");
            windowActions << addWidget(spacerRight);
        }
        updateDecorationGeometry();
        return;
    }

    const auto makeWindowButton = [this](QChar code) -> QToolButton * {
        QToolButton *button = nullptr;
        // Breeze's buttons only over Breeze: another decoration gets the icon theme's.
        if (kdeLook && usesBreeze()) {
            static const QString codes = QStringLiteral("IAX");
            const int index = codes.indexOf(code);
            if (index >= 0) {
                button = new BreezeButton(this, BreezeButton::Kind(index), titleBarColors.negative);
                button->setObjectName(
                        QStringList({ "minimizeButton", "maximizeButton", "closeButton" })
                                .at(index));
                button->setToolTip(
                        QStringList({ tr("Minimize"), tr("Maximize"), tr("Close") }).at(index));
            }
        }
        if (code == 'I') {
            if (!button)
                button = makeButton(this, "minimizeButton", "window-minimize", "_", tr("Minimize"));
            connect(button, &QToolButton::clicked, this, &QVZoomBar::minimizeRequested);
        } else if (code == 'A') {
            if (!button)
                button = makeButton(this, "maximizeButton", "window-maximize",
                                    QString::fromUtf8("□"), tr("Maximize"));
            connect(button, &QToolButton::clicked, this, &QVZoomBar::maximizeToggleRequested);
            maximizeButton = button;
        } else if (code == 'X') {
            if (!button)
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
    // The bar becomes the title bar: the user's decoration, if it can be hosted.
    if (on && !decorationTried)
        loadDecoration();
    if (decoration) {
        setWindowButtonLayout(buttonsLeft, buttonsRight);
        updateDecorationGeometry();
    }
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
    updateDecorationWindow();
    if (!maximizeButton)
        return;
    maximizeButton->setToolTip(maximized ? tr("Restore") : tr("Maximize"));
    if (kdeLook && usesBreeze()) {
        static_cast<BreezeButton *>(maximizeButton)->setMaximized(maximized);
        return;
    }
    const QString iconName = maximized ? "window-restore" : "window-maximize";
    const QIcon icon = QIcon::fromTheme(iconName + "-symbolic", QIcon::fromTheme(iconName));
    if (icon.isNull())
        maximizeButton->setText(maximized ? QString::fromUtf8("❐") : QString::fromUtf8("□"));
    else
        maximizeButton->setIcon(icon);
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
