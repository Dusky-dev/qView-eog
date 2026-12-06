#ifndef QVFULLSCREENTOOLBAR_H
#define QVFULLSCREENTOOLBAR_H

#include <QFrame>
#include <functional>

class MainWindow;
class QMenu;
class QPropertyAnimation;
class QTimer;
class QToolButton;
class QVGraphicsView;

// eog's fullscreen popup (fullscreen-toolbar.ui in a revealer, eog-window.c): in fullscreen, a
// toolbar slides down from the top when the pointer reaches the top 5 px of the screen, and
// goes again 2 s after the pointer last moved, unless the pointer is on it. The pointer is
// hidden after the same 2 s. Its buttons act through the window's own actions.
class QVFullscreenToolbar : public QFrame
{
    Q_OBJECT

public:
    QVFullscreenToolbar(QVGraphicsView *view, MainWindow *window,
                        std::function<bool()> isSlideshowRunning);

    // Holds this window's clones of the actions; untrack them when the window closes.
    QMenu *actionHolder() const { return holder; }

    void setFullscreen(bool fullscreen);
    bool isRevealed() const { return revealed; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QToolButton *addButton(const QString &key, const QString &name, const QString &iconName,
                           const QString &text, const QString &toolTip);
    void addSeparator();
    void reveal();
    void conceal();
    void restartTimeout();
    void timeout();
    void place();
    void updateToggles();
    void setPointerHidden(bool hidden);

    QVGraphicsView *view;
    MainWindow *window;
    std::function<bool()> slideshowRunning;
    QMenu *holder;
    QToolButton *bestFitButton = nullptr;
    QToolButton *pauseButton = nullptr;
    QTimer *hideTimer;
    QPropertyAnimation *slide;
    bool fullscreen = false;
    bool revealed = false;
    bool hovered = false;
    bool pointerHidden = false;
};

#endif // QVFULLSCREENTOOLBAR_H
