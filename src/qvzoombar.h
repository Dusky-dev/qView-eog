#ifndef QVZOOMBAR_H
#define QVZOOMBAR_H

#include <QToolBar>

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

signals:
    void fullscreenRequested();
    // A ⋮ menu entry (a clone of a qView action) was chosen.
    void menuActionTriggered(QAction *action);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QVGraphicsView *view;
    QLineEdit *field = nullptr;
    QToolButton *zoomIn = nullptr;
    QToolButton *zoomOut = nullptr;
    QMenu *levelMenu = nullptr;
    QMenu *menu = nullptr;
};

#endif // QVZOOMBAR_H
