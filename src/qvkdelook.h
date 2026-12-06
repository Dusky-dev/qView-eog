#ifndef QVKDELOOK_H
#define QVKDELOOK_H

#include <QColor>
#include <QHash>
#include <QPalette>
#include <QString>
#include <QStringList>

class QFont;
struct QVDecorationConfig;
class QVDecorationHost;

// What a frameless window needs to look like Breeze, KDE's window decoration, under Plasma:
// the title bar colours of the user's colour scheme (as KWin's DecorationPalette takes them)
// and Breeze's sizes (breeze.h, KDecoration's DecorationSettings).
namespace QVKdeLook {

// Plasma is the desktop (XDG_CURRENT_DESKTOP names KDE).
bool isPlasma();

// The user's KDE config files of that name (kwinrc, kdeglobals), the one that wins first, as
// KConfig cascades them: the config directory's, then Plasma's kdedefaults (where a global
// theme, such as one applied from System Settings, puts its settings: Plasma adds it to
// XDG_CONFIG_DIRS, and a setting equal to it is left out of the config directory's file),
// then the other XDG_CONFIG_DIRS'. In a Flatpak, where the config directory is the app's own,
// the host's ~/.config and ~/.config/kdedefaults ones. Empty when there is none.
QStringList configFiles(const QString &name);

// A KConfig file's entries by group: a nested group such as [Colors:Header][Inactive] is
// "Colors:Header/Inactive". QSettings can't be used: it cuts that name at the first "]" and
// mixes the two groups. Keys with a [$e]-style or locale suffix are left out.
QHash<QString, QHash<QString, QString>> readKConfig(const QString &path);
// The files of a cascade (configFiles) together: each key from the first file that has it.
QHash<QString, QHash<QString, QString>> readKConfig(const QStringList &paths);

// KColorUtils::mix: c1 moved by bias (0 to 1) towards c2.
QColor mix(const QColor &c1, const QColor &c2, qreal bias);

struct TitleBarColors
{
    QColor activeBackground;
    QColor activeForeground;
    QColor inactiveBackground;
    QColor inactiveForeground;
    // The edge of the window (Breeze's outline mixes it with the text colour).
    QColor activeFrame;
    QColor inactiveFrame;
    // The close button's red.
    QColor negative;
    // [KDE] frameContrast: how far the outline goes towards the text colour.
    qreal frameContrast = 0.2;
    // From the colour scheme, not from the fallback palette.
    bool fromScheme = false;
};

// kdeglobals' title bar colours, in KWin's order: the [Colors:Header] set (its [Inactive]
// subgroup for an inactive window), else the old [WM] group, else the [Colors:Window] set. What
// the file doesn't give comes from the palette (a missing or empty file gives only that).
TitleBarColors titleBarColors(const QStringList &kdeglobals, const QPalette &fallback);
inline TitleBarColors titleBarColors(const QString &kdeglobalsPath, const QPalette &fallback)
{
    return titleBarColors(QStringList{ kdeglobalsPath }, fallback);
}

// KDecoration's grid unit for the font: the height of "M", made even.
int gridUnit(const QFont &font);
// Breeze's button size: two grid units (the default "Normal" size).
int buttonSize(const QFont &font);
// Breeze's window corner radius: 2.5 small spacings, where a small spacing is a quarter of the
// grid unit, at least 2 px (always 2 on Wayland, which scales the window as a whole).
qreal cornerRadius(const QFont &font);

// kwinrc's window decoration ([org.kde.kdecoration2] library, theme, BorderSize,
// BorderSizeAuto) and the title bar colours, for the decoration module. The buttons are left
// for the caller.
QVDecorationConfig decorationConfig(const QStringList &kwinrc, const TitleBarColors &colors);
QVDecorationConfig decorationConfig(const QString &kwinrcPath, const TitleBarColors &colors);
// The decoration module's host (src/kdecoration), from the executable's folder or the install
// folder; null when the module isn't there or can't load (QTEOG_NO_DECORATION_MODULE set to
// anything but 0 skips it).
QVDecorationHost *createDecorationHost();

} // namespace QVKdeLook

#endif // QVKDELOOK_H
