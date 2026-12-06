#ifndef QVOVERLAYBUTTONS_H
#define QVOVERLAYBUTTONS_H

#include <QElapsedTimer>
#include <QObject>

class MainWindow;
class QAction;
class QMenu;
class QTimer;
class QToolButton;
class QVariantAnimation;
class QVGraphicsView;

// eog_scroll_view's overlay buttons: previous and next at the side edges, the rotate pair at
// the bottom, shown when the pointer moves over the image and faded out two seconds after it
// stops. They act through the window's own actions, so they are enabled and disabled with them.
class QVOverlayButtons : public QObject
{
    Q_OBJECT

public:
    QVOverlayButtons(QVGraphicsView *view, MainWindow *window);

    // Holds this window's clones of the actions; untrack them when the window closes.
    QMenu *actionHolder() const { return holder; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QToolButton *addButton(const QString &key, const QString &name, int kind,
                           const QString &toolTip);
    void reveal();
    void hideTimeout();
    void setOpacity(qreal opacity);
    void place();

    QVGraphicsView *view;
    MainWindow *window;
    QMenu *holder;
    QList<QToolButton *> buttons;
    QToolButton *previousButton;
    QToolButton *nextButton;
    QToolButton *rotateLeftButton;
    QToolButton *rotateRightButton;
    QTimer *hideTimer;
    QVariantAnimation *fade;
    QElapsedTimer sinceLastMove;
    bool shown = false;
    bool hovered = false;
};

#endif // QVOVERLAYBUTTONS_H
