#ifndef QVDECORATIONHOST_H
#define QVDECORATIONHOST_H

#include <QColor>
#include <QFont>
#include <QRectF>
#include <QString>
#include <QtPlugin>

#include <functional>

class QEvent;
class QPainter;

// What the bar needs from the window decoration the user chose in Plasma (kwinrc's
// [org.kde.kdecoration2]): its title strip, painted by the decoration plugin itself, with its own
// window buttons. The plugin is hosted by an optional module (src/kdecoration) that alone links
// KDecoration3, whose hosting interface is private and tied to the Plasma version: when the module
// is missing or can't load, qtEog runs without it.
struct QVDecorationConfig
{
    // kwinrc's library and theme (an Aurorae SVG theme is "__aurorae__svg__<folder>").
    QString library;
    QString theme;
    // The buttons the bar shows, as KWin's codes (I minimise, A maximise, X close).
    QString buttonsLeft;
    QString buttonsRight;
    // kwinrc's BorderSize, and BorderSizeAuto (then the plugin's recommended size).
    QString borderSize;
    bool borderSizeAuto = true;
    // KWin's decoration palette (QVKdeLook::titleBarColors).
    QColor activeTitleBar;
    QColor inactiveTitleBar;
    QColor activeForeground;
    QColor inactiveForeground;
    QColor activeFrame;
    QColor inactiveFrame;
    QColor warningForeground;
    QFont titleFont;
    bool alphaChannelSupported = false;
};

class QVDecorationHost
{
public:
    virtual ~QVDecorationHost() = default;

    // Creates the configured decoration. False when it can't be loaded or exposes no buttons
    // to place the bar's controls around (an Aurorae QML theme, for one).
    virtual bool load(const QVDecorationConfig &config) = 0;
    // The window the strip belongs to.
    virtual void setWindow(qreal width, bool active, bool maximized, qreal devicePixelRatio) = 0;
    // The strip: the decoration's top border, as wide as the window.
    virtual qreal stripHeight() const = 0;
    // The window's corner radius as the decoration draws it (0 for square corners, or without
    // an alpha channel): its own, else measured from what it leaves see-through, against how
    // see-through the strip itself is (a translucent one, for blur behind it, isn't a corner).
    virtual qreal cornerRadius() const = 0;
    // The left and right button groups in the strip (empty when a side has none).
    virtual QRectF leftButtons() const = 0;
    virtual QRectF rightButtons() const = 0;
    // Paints the strip at (0, 0).
    virtual void paint(QPainter *painter) = 0;
    // Paints only the strip's buttons, where paint() puts them, on what is already there.
    virtual void paintButtons(QPainter *painter) = 0;
    // A hover or mouse event, in strip coordinates; accepted when a button took it.
    virtual void sendEvent(QEvent *event) = 0;

    std::function<void()> repaintNeeded;
    // The strip's height or the buttons' places changed.
    std::function<void()> geometryChanged;
    std::function<void()> closeRequested;
    std::function<void()> minimizeRequested;
    std::function<void()> maximizeToggleRequested;
};

class QVDecorationHostFactory
{
public:
    virtual ~QVDecorationHostFactory() = default;
    virtual QVDecorationHost *create() = 0;
};

#define QVDecorationHostFactory_iid "io.github.dusky_dev.qtEog.DecorationHostFactory/3"
Q_DECLARE_INTERFACE(QVDecorationHostFactory, QVDecorationHostFactory_iid)

#endif // QVDECORATIONHOST_H
