#include "qvkdelook.h"
#include "qvdecorationhost.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPluginLoader>
#include <QStandardPaths>
#include <QStringList>
#include <QTextStream>

namespace {

using Groups = QHash<QString, QHash<QString, QString>>;

// A KConfig colour: "r,g,b" or "r,g,b,a", or a name such as "#rrggbb".
QColor parseColor(const QString &text)
{
    const QStringList parts = text.split(',');
    if (parts.size() == 3 || parts.size() == 4) {
        int values[4] = { 0, 0, 0, 255 };
        for (int i = 0; i < parts.size(); i++) {
            bool ok = false;
            values[i] = parts.at(i).trimmed().toInt(&ok);
            if (!ok || values[i] < 0 || values[i] > 255)
                return QColor();
        }
        return QColor(values[0], values[1], values[2], values[3]);
    }
    const QColor named(text.trimmed());
    return named.isValid() ? named : QColor();
}

QColor colorAt(const Groups &groups, const QString &group, const QString &key)
{
    return parseColor(groups.value(group).value(key));
}

QColor firstValid(std::initializer_list<QColor> colors)
{
    for (const QColor &color : colors)
        if (color.isValid())
            return color;
    return QColor();
}

} // namespace

bool QVKdeLook::isPlasma()
{
    return qEnvironmentVariable("XDG_CURRENT_DESKTOP")
            .split(':')
            .contains("KDE", Qt::CaseInsensitive);
}

QString QVKdeLook::configFile(const QString &name)
{
    // A Flatpak's config directory is its own; with --filesystem=host the user's is in reach.
    if (!qEnvironmentVariableIsEmpty("FLATPAK_ID")) {
        const QString host = QDir::home().filePath(".config/" + name);
        if (QFileInfo(host).isFile())
            return host;
    }
    return QStandardPaths::locate(QStandardPaths::GenericConfigLocation, name);
}

QHash<QString, QHash<QString, QString>> QVKdeLook::readKConfig(const QString &path)
{
    Groups groups;
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly | QIODevice::Text))
        return groups;
    QTextStream stream(&file);
    QString group;
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        if (line.startsWith('[')) {
            // [A][B] is group B inside group A.
            const int end = line.lastIndexOf(']');
            group = end > 0 ? line.mid(1, end - 1).split("][").join('/') : QString();
            continue;
        }
        const int equals = line.indexOf('=');
        if (equals <= 0)
            continue;
        const QString key = line.left(equals).trimmed();
        if (key.contains('['))
            continue;
        groups[group][key] = line.mid(equals + 1).trimmed();
    }
    return groups;
}

QColor QVKdeLook::mix(const QColor &c1, const QColor &c2, qreal bias)
{
    if (!(bias > 0))
        return c1;
    if (bias >= 1)
        return c2;
    const auto channel = [bias](qreal a, qreal b) { return a + (b - a) * bias; };
    return QColor::fromRgbF(channel(c1.redF(), c2.redF()), channel(c1.greenF(), c2.greenF()),
                            channel(c1.blueF(), c2.blueF()), channel(c1.alphaF(), c2.alphaF()));
}

QVKdeLook::TitleBarColors QVKdeLook::titleBarColors(const QString &kdeglobalsPath,
                                                    const QPalette &fallback)
{
    const Groups groups = readKConfig(kdeglobalsPath);
    TitleBarColors colors;
    colors.activeBackground = fallback.color(QPalette::Active, QPalette::Window);
    colors.activeForeground = fallback.color(QPalette::Active, QPalette::WindowText);
    colors.inactiveBackground = fallback.color(QPalette::Inactive, QPalette::Window);
    colors.inactiveForeground = fallback.color(QPalette::Inactive, QPalette::WindowText);
    colors.activeFrame = colors.activeBackground;
    colors.inactiveFrame = colors.inactiveBackground;
    // Breeze's negative text.
    colors.negative = QColor(218, 68, 83);

    bool ok = false;
    const qreal contrast = groups.value("KDE").value("frameContrast").toDouble(&ok);
    if (ok && contrast >= 0 && contrast <= 1)
        colors.frameContrast = contrast;

    const auto take = [&colors](const QColor &activeBackground, const QColor &activeForeground,
                                const QColor &inactiveBackground,
                                const QColor &inactiveForeground) {
        if (!activeBackground.isValid() || !activeForeground.isValid())
            return false;
        colors.activeBackground = activeBackground;
        colors.activeForeground = activeForeground;
        colors.inactiveBackground = firstValid({ inactiveBackground, activeBackground });
        colors.inactiveForeground = firstValid({ inactiveForeground, activeForeground });
        colors.activeFrame = colors.activeBackground;
        colors.inactiveFrame = colors.inactiveBackground;
        colors.fromScheme = true;
        return true;
    };

    // The header colour set (Plasma 5.24 and later): KWin's choice when the scheme has one.
    if (groups.contains("Colors:Header")) {
        const QString active = "Colors:Header";
        const QString inactive = "Colors:Header/Inactive";
        if (take(colorAt(groups, active, "BackgroundNormal"),
                 colorAt(groups, active, "ForegroundNormal"),
                 colorAt(groups, inactive, "BackgroundNormal"),
                 colorAt(groups, inactive, "ForegroundNormal"))) {
            // KWin takes the inactive set's negative text for the close button.
            colors.negative =
                    firstValid({ colorAt(groups, inactive, "ForegroundNegative"),
                                 colorAt(groups, active, "ForegroundNegative"), colors.negative });
            return colors;
        }
    }

    // Older schemes: the [WM] group, with KWin's defaults for what it leaves out.
    if (groups.contains("WM")) {
        const QColor activeBackground =
                firstValid({ colorAt(groups, "WM", "activeBackground"),
                             fallback.color(QPalette::Active, QPalette::Highlight) });
        const QColor activeForeground =
                firstValid({ colorAt(groups, "WM", "activeForeground"),
                             fallback.color(QPalette::Active, QPalette::HighlightedText) });
        if (take(activeBackground, activeForeground, colorAt(groups, "WM", "inactiveBackground"),
                 firstValid({ colorAt(groups, "WM", "inactiveForeground"),
                              activeForeground.darker() }))) {
            colors.activeFrame = firstValid({ colorAt(groups, "WM", "frame"),
                                              fallback.color(QPalette::Active, QPalette::Window) });
            colors.inactiveFrame =
                    firstValid({ colorAt(groups, "WM", "inactiveFrame"), colors.activeFrame });
            colors.negative = firstValid(
                    { colorAt(groups, "Colors:Window", "ForegroundNegative"), QColor(237, 21, 2) });
            return colors;
        }
    }

    // Neither: the window colour set.
    const QString window = "Colors:Window";
    const QString windowInactive = "Colors:Window/Inactive";
    if (take(colorAt(groups, window, "BackgroundNormal"),
             colorAt(groups, window, "ForegroundNormal"),
             colorAt(groups, windowInactive, "BackgroundNormal"),
             colorAt(groups, windowInactive, "ForegroundNormal"))) {
        colors.negative =
                firstValid({ colorAt(groups, windowInactive, "ForegroundNegative"),
                             colorAt(groups, window, "ForegroundNegative"), colors.negative });
    }
    return colors;
}

int QVKdeLook::gridUnit(const QFont &font)
{
    const int height = QFontMetrics(font).boundingRect(QLatin1Char('M')).height();
    return height % 2 == 0 ? height : height + 1;
}

int QVKdeLook::buttonSize(const QFont &font)
{
    return 2 * gridUnit(font);
}

qreal QVKdeLook::cornerRadius(const QFont &font)
{
    const int smallSpacing =
            QGuiApplication::platformName() == "wayland" ? 2 : qMax(2, gridUnit(font) / 4);
    return 2.5 * smallSpacing;
}

QVDecorationConfig QVKdeLook::decorationConfig(const QString &kwinrcPath,
                                               const TitleBarColors &colors)
{
    // KWin's DecorationBridge and SettingsImpl::readSettings: Breeze when no library is set.
    const auto group = readKConfig(kwinrcPath).value("org.kde.kdecoration2");
    QVDecorationConfig config;
    config.library = group.value("library", "org.kde.breeze");
    config.theme = group.value("theme");
    config.borderSize = group.value("BorderSize", "Normal");
    config.borderSizeAuto = group.value("BorderSizeAuto", "true").toLower() != "false";
    config.activeTitleBar = colors.activeBackground;
    config.inactiveTitleBar = colors.inactiveBackground;
    config.activeForeground = colors.activeForeground;
    config.inactiveForeground = colors.inactiveForeground;
    config.activeFrame = colors.activeFrame;
    config.inactiveFrame = colors.inactiveFrame;
    config.warningForeground = colors.negative;
    config.titleFont = QFontDatabase::systemFont(QFontDatabase::TitleFont);
    return config;
}

QVDecorationHost *QVKdeLook::createDecorationHost()
{
    const QByteArray skip = qgetenv("QTEOG_NO_DECORATION_MODULE");
    if (!skip.isEmpty() && skip != "0")
        return nullptr;
    QStringList folders = { QCoreApplication::applicationDirPath() };
#ifdef QV_DECORATION_MODULE_DIR
    folders << QStringLiteral(QV_DECORATION_MODULE_DIR);
#endif
    for (const QString &folder : std::as_const(folders)) {
        const QString path = QDir(folder).filePath("qteog-kdecoration.so");
        if (!QFileInfo::exists(path))
            continue;
        QPluginLoader loader(path);
        // A module built against another Plasma version fails here, and the bar does without.
        auto *factory = qobject_cast<QVDecorationHostFactory *>(loader.instance());
        if (factory)
            return factory->create();
        qWarning("qtEog: the window decoration module didn't load: %s",
                 qPrintable(loader.errorString()));
    }
    return nullptr;
}
