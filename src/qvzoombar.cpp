#include "qvzoombar.h"
#include "qvapplication.h"
#include "qvgraphicsview.h"
#include "zoommath.h"

#include <QAction>
#include <QEvent>
#include <QFontMetrics>
#include <QIcon>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QToolButton>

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
    const QIcon icon = QIcon::fromTheme(iconName);
    if (icon.isNull())
        button->setText(fallbackText);
    else
        button->setIcon(icon);
    return button;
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

    QIcon dropIcon = QIcon::fromTheme("go-down");
    auto *dropAction =
            field->addAction(dropIcon.isNull() ? QIcon() : dropIcon, QLineEdit::TrailingPosition);
    if (dropIcon.isNull())
        dropAction->setText(QString::fromUtf8("▾"));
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
    addWidget(spacer);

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
    actionManager.addCloneOfAction(menu, "options");
    actionManager.addCloneOfAction(menu, "about");
    connect(menu, &QMenu::triggered, this, &QVZoomBar::menuActionTriggered);

    auto *gearButton =
            makeButton(this, "gearButton", "open-menu", QString::fromUtf8("⋮"), tr("Menu"));
    gearButton->setMenu(menu);
    gearButton->setPopupMode(QToolButton::InstantPopup);
    addWidget(gearButton);

    const auto updateEnabled = [this, zoomOutButton, zoomInButton]() {
        const bool loaded = this->view->getCurrentFileDetails().isPixmapLoaded;
        zoomOutButton->setEnabled(loaded);
        zoomInButton->setEnabled(loaded);
        field->setEnabled(loaded);
        if (loaded)
            setZoomLevel(this->view->getZoomLevel());
        else
            field->clear();
    };
    connect(view, &QVGraphicsView::fileChanged, this, updateEnabled);
    connect(view, &QVGraphicsView::zoomLevelChanged, this, &QVZoomBar::setZoomLevel);
    updateEnabled();
}

QVZoomBar::~QVZoomBar()
{
    // The menu's clones are registered with the action manager; drop them before they go.
    qvApp->getActionManager().untrackClonedActions(menu);
}

void QVZoomBar::setZoomLevel(qreal level)
{
    if (!view->getCurrentFileDetails().isPixmapLoaded) {
        field->clear();
        return;
    }
    field->setText(QVZoom::formatPercent(level));
}

bool QVZoomBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == field && event->type() == QEvent::KeyPress
        && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
        setZoomLevel(view->getZoomLevel());
        view->setFocus();
        return true;
    }
    return QToolBar::eventFilter(watched, event);
}
