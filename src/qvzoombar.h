#ifndef QVZOOMBAR_H
#define QVZOOMBAR_H

#include "qvdecorationhost.h"
#include "qvkdelook.h"

#include <QImage>
#include <QPair>
#include <QToolBar>

#include <memory>

class QLabel;
class QLineEdit;
class QMenu;
class QToolButton;
class QVGraphicsView;

// The slim bar under the title bar: eog's header-bar controls (zoom entry, fullscreen, gear
// menu; eog-window.c and eog-zoom-entry.c).
class QVZoomBar : public QToolBar
{
    Q_OBJECT

public:
    explicit QVZoomBar(QVGraphicsView *view, QWidget *parent);
    ~QVZoomBar() override;

    void setZoomLevel(qreal level);

    QLineEdit *zoomField() const { return field; }
    QMenu *zoomMenu() const { return levelMenu; }
    QMenu *gearMenu() const { return menu; }

    // The title and the window buttons, for a window without the system title bar.
    void setWindowControls(bool on);
    bool hasWindowControls() const { return windowControls; }
    // Shown shortened with "…" when it doesn't fit; the tooltip then has all of it.
    void setTitle(const QString &title);
    void setMaximizedLook(bool maximized);
    // The window buttons' places, as codes: I minimise, A maximise, X close; left of the zoom
    // controls, and after the menu.
    void setWindowButtonLayout(const QString &left, const QString &right);
    // KWin's button places under Plasma (see kwinButtonLayout), else eog's: all on the right.
    static QPair<QString, QString> windowButtonLayout();
    // kwinrc's, with KWin's defaults, keeping only the buttons the bar has.
    static QPair<QString, QString> kwinButtonLayout(const QStringList &kwinrc);
    static QPair<QString, QString> kwinButtonLayout(const QString &kwinrcPath)
    {
        return kwinButtonLayout(QStringList{ kwinrcPath });
    }
    // Breeze's look under Plasma: the colour scheme's title bar colours (an inactive window
    // takes the inactive ones) and Breeze's window buttons. Set by the bar itself under Plasma.
    void setKdeLook(const QVKdeLook::TitleBarColors &colors);
    bool hasKdeLook() const { return kdeLook; }
    const QVKdeLook::TitleBarColors &kdeColors() const { return titleBarColors; }
    // The window decoration chosen in Plasma (kwinrc), drawn by its own plugin through the
    // optional decoration module: the bar is then its title strip, with its window buttons.
    // Tried when the bar becomes the title bar; without it, the bar keeps its own buttons.
    bool hasHostedDecoration() const { return decorated(); }
    // Plasma's decoration is Breeze (or none is set, Breeze being KWin's default), or the
    // desktop isn't Plasma: only then may the bar draw Breeze's buttons itself.
    bool usesBreeze() const;
    // The decoration's button groups as drawn, in the bar's coordinates (empty without one).
    QRect decorationButtonsRect(bool left) const;
    // The hosted decoration's window corner radius (0 without one, or for square corners).
    qreal decorationCornerRadius() const;

    // With the hosted decoration, as high as its strip, or as the bar's controls where they
    // need more (for the window's first size).
    QSize sizeHint() const override;

    // The narrowest the bar can be with every control in view (the title gets 60 px).
    int controlsMinimumWidth() const;
    QLabel *titleLabel() const { return title; }

signals:
    void fullscreenRequested();
    // A ⋮ menu entry (a clone of a qView action) was chosen.
    void menuActionTriggered(QAction *action);
    void minimizeRequested();
    void maximizeToggleRequested();
    void closeRequested();

protected:
    bool event(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QVGraphicsView *view;
    QLineEdit *field = nullptr;
    QToolButton *zoomIn = nullptr;
    QToolButton *zoomOut = nullptr;
    QMenu *levelMenu = nullptr;
    QMenu *menu = nullptr;

    void updateTitleText();
    bool decorated() const { return decoration && windowControls; }
    void loadDecoration();
    void updateDecorationWindow();
    void updateDecorationGeometry();
    void updateDecorationColors();
    QRect stripButtonsRect(bool left) const;
    int stripHeight() const;
    int decoratedHeight() const;
    int decorationOffset() const;
    QImage renderStrip(qreal devicePixelRatio) const;

    QVDecorationConfig decorationConfig;
    std::unique_ptr<QVDecorationHost> decoration;
    bool decorationTried = false;
    qreal cornerRadius = 0;
    // Over each button group: passes the pointer to the decoration.
    QWidget *decorationLeft = nullptr;
    QWidget *decorationRight = nullptr;
    // In the bar's layout: keep the controls clear of the button groups.
    QWidget *spacerLeft = nullptr;
    QWidget *spacerRight = nullptr;
    QColor stripColor;

    bool kdeLook = false;
    QVKdeLook::TitleBarColors titleBarColors;
    QString buttonsLeft;
    QString buttonsRight;
    bool windowControls = false;
    bool maximizedLook = false;
    QString fullTitle;
    QLabel *title = nullptr;
    QToolButton *maximizeButton = nullptr;
    QAction *spacerAction = nullptr;
    QAction *titleAction = nullptr;
    QList<QAction *> windowActions;
};

#endif // QVZOOMBAR_H
