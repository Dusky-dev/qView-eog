#include "settingsmanager.h"

#include <QSettings>
#include <QKeySequence>
#include <QTranslator>
#include <QLocale>
#include <QCoreApplication>
#include <QDir>
#include <QMetaEnum>

#include <QDebug>

// Setting definition structure for initialization
struct SettingDefinition
{
    SettingsManager::Setting setting;
    QVariant defaultValue;
    const char *key;
};

// Master list of all settings with their data and keys
static const SettingDefinition settingDefinitions[] = {
    // Window settings
    { SettingsManager::Setting::BgColorEnabled, true, "bgcolorenabled" },
    { SettingsManager::Setting::BgColor, "#000000", "bgcolor" },
    { SettingsManager::Setting::TitleBarMode, 1, "titlebarmode" },
    { SettingsManager::Setting::WindowResizeMode, 1, "windowresizemode" },
    // eog: no minimum relative to the screen (it has a fixed 360x350), and a window that would
    // not fit the screen is scaled to 85% of it.
    { SettingsManager::Setting::MinWindowResizedPercentage, 0, "minwindowresizedpercentage" },
    { SettingsManager::Setting::MaxWindowResizedPercentage, 85, "maxwindowresizedpercentage" },
    { SettingsManager::Setting::HideTitlebar, false, "hidetitlebar" },
    { SettingsManager::Setting::ForceDarkMode, true, "forcedarkmode" },
    { SettingsManager::Setting::QuitOnLastWindow, false, "quitonlastwindow" },
    { SettingsManager::Setting::MenuBarEnabled, false, "menubarenabled" },
    { SettingsManager::Setting::FullScreenDetails, false, "fullscreendetails" },
    { SettingsManager::Setting::CtrlDragWindow, false, "ctrldragwindow" },
    { SettingsManager::Setting::SystemTitleBar, false, "systemtitlebar" },
    // Image settings
    { SettingsManager::Setting::FilteringEnabled, true, "filteringenabled" },
    { SettingsManager::Setting::ScalingEnabled, true, "scalingenabled" },
    { SettingsManager::Setting::ScalingTwoEnabled, true, "scalingtwoenabled" },
    { SettingsManager::Setting::ScaleFactor, 5, "scalefactor" },
    { SettingsManager::Setting::ScrollZoom, 1, "scrollzoom" },
    { SettingsManager::Setting::FractionalZoom, false, "fractionalzoom" },
    { SettingsManager::Setting::CursorZoom, true, "cursorzoom" },
    { SettingsManager::Setting::CropMode, 0, "cropmode" },
    { SettingsManager::Setting::PastActualSizeEnabled, false, "pastactualsizeenabled" },
    { SettingsManager::Setting::ColorSpaceConversion, 1, "colorspaceconversion" },
    // Miscellaneous settings
    { SettingsManager::Setting::Language, "system", "language" },
    { SettingsManager::Setting::SortMode, 0, "sortmode" },
    { SettingsManager::Setting::SortDescending, false, "sortdescending" },
    { SettingsManager::Setting::PreloadingMode, 1, "preloadingmode" },
    { SettingsManager::Setting::LoopFoldersEnabled, true, "loopfoldersenabled" },
    { SettingsManager::Setting::SlideshowReversed, false, "slideshowreversed" },
    { SettingsManager::Setting::SlideshowTimer, 5, "slideshowtimer" },
    { SettingsManager::Setting::AfterDelete, 2, "afterdelete" },
    { SettingsManager::Setting::AskDelete, true, "askdelete" },
    { SettingsManager::Setting::AllowMimeContentDetection, false, "allowmimecontentdetection" },
    { SettingsManager::Setting::SaveRecents, true, "saverecents" },
    { SettingsManager::Setting::UpdateNotifications, false, "updatenotifications" },
    { SettingsManager::Setting::SkipHidden, true, "skiphidden" },
    // eog's Preferences, with eog's defaults (org.gnome.eog.gschema.xml): interpolate,
    // extrapolate, autorotate, transparency (0 check pattern, 1 custom colour, 2 as background),
    // trans-color, upscale and loop.
    { SettingsManager::Setting::SmoothZoomOut, true, "smoothzoomout" },
    { SettingsManager::Setting::SmoothZoomIn, true, "smoothzoomin" },
    { SettingsManager::Setting::AutoRotate, true, "autorotate" },
    { SettingsManager::Setting::TransparencyMode, 0, "transparencymode" },
    { SettingsManager::Setting::TransparencyColor, "#000000", "transparencycolor" },
    { SettingsManager::Setting::FullscreenUpscale, true, "fullscreenupscale" },
    { SettingsManager::Setting::SlideshowLoop, true, "slideshowloop" }
};

// settingKeys is a file-static variable, it doesn't need to be a member
static QVector<QString> settingKeys;

SettingsManager::SettingsManager(QObject *parent) : QObject(parent)
{
    initializeSettingDataCache();
    migrateFromUpstreamDefaults();
    loadSettings();
    loadTranslation();
}

void SettingsManager::migrateFromUpstreamDefaults()
{
    QSettings settings;
    // A step number, so a settings file already migrated by an earlier build still gets the
    // later steps.
    const int done = settings.value("eogmigration", 0).toInt();
    if (done >= 3)
        return;

    if (done < 1)
        migrateStep1(settings);
    if (done < 2)
        migrateStep2(settings);

    // Step 3: the background is black, as eog's. The options dialog saves every value, so the
    // old default #212121 is in the file of anyone who pressed OK there.
    if (settings.value("options/bgcolor").toString().compare("#212121", Qt::CaseInsensitive) == 0)
        settings.remove("options/bgcolor");

    settings.setValue("eogmigration", 3);
}

void SettingsManager::migrateStep2(QSettings &settings)
{
    // Step 2: F now toggles fit and Ctrl+0 is actual size, as in eog. Saved copies of the old
    // defaults would clash with them.
    settings.beginGroup("shortcuts");
    if (settings.contains("mirror")
        && settings.value("mirror").toStringList()
                == QStringList(QKeySequence(Qt::Key_F).toString()))
        settings.remove("mirror");
    if (settings.contains("resetzoom")
        && settings.value("resetzoom").toStringList()
                == QStringList(QKeySequence(Qt::CTRL | Qt::Key_0).toString()))
        settings.remove("resetzoom");
    // The earlier build of this fork saved Actual Size as 1 alone; it now also has Ctrl+0.
    if (settings.contains("actualsize")
        && settings.value("actualsize").toStringList()
                == QStringList(QKeySequence(Qt::Key_1).toString()))
        settings.remove("actualsize");
    settings.endGroup();
}

void SettingsManager::migrateStep1(QSettings &settings)
{
    settings.beginGroup("options");
    if (settings.contains("scalefactor") && settings.value("scalefactor").toInt() == 25)
        settings.remove("scalefactor");
    if (settings.contains("pastactualsizeenabled")
        && settings.value("pastactualsizeenabled").toBool())
        settings.remove("pastactualsizeenabled");
    if (settings.contains("minwindowresizedpercentage")
        && settings.value("minwindowresizedpercentage").toInt() == 20)
        settings.remove("minwindowresizedpercentage");
    if (settings.contains("maxwindowresizedpercentage")
        && settings.value("maxwindowresizedpercentage").toInt() == 70)
        settings.remove("maxwindowresizedpercentage");
    settings.endGroup();

    const auto bindings = [](QKeySequence::StandardKey key) {
        QStringList strings;
        const auto sequences = QKeySequence::keyBindings(key);
        for (const auto &sequence : sequences)
            strings << sequence.toString();
        return strings;
    };
    QStringList oldZoomIn = bindings(QKeySequence::ZoomIn);
    const QString ctrlEqual = QKeySequence(Qt::CTRL | Qt::Key_Equal).toString();
    if (!oldZoomIn.contains(ctrlEqual))
        oldZoomIn << ctrlEqual;
    const QStringList oldZoomOut = bindings(QKeySequence::ZoomOut);

    // A saved upstream default would also clash with the new Ctrl +/- level actions.
    settings.beginGroup("shortcuts");
    if (settings.contains("zoomin") && settings.value("zoomin").toStringList() == oldZoomIn)
        settings.remove("zoomin");
    if (settings.contains("zoomout") && settings.value("zoomout").toStringList() == oldZoomOut)
        settings.remove("zoomout");
    settings.endGroup();
}

QString SettingsManager::getSystemLanguage() const
{
    auto entries = QDir(":/i18n/").entryList();
    entries.prepend("qview_en.ts");
    const auto centries = entries;

    const auto languages = QLocale::system().uiLanguages();
    for (auto language : languages) {
        language.replace('-', '_');
        const auto countryless = language.left(2);

        for (auto entry : centries) {
            entry.remove(0, 6);
            entry.remove(entry.length() - 3, 3);

            if (entry == language)
                return language;

            if (entry == countryless)
                return countryless;
        }
    }
    return "en";
}

bool SettingsManager::loadTranslation() const
{
    QString lang = getString("language");
    if (lang == "system")
        lang = getSystemLanguage();

    if (lang == "en")
        return true;

    QTranslator *translator = new QTranslator();
    bool success = translator->load("qview_" + lang + ".qm", QLatin1String(":/i18n"));
    if (success) {
        qInfo() << "Loaded translation" << lang;
        QCoreApplication::installTranslator(translator);
    }
    return success;
}

void SettingsManager::loadSettings()
{
    QSettings settings;
    settings.beginGroup("options");
    bool changed = false;

    // Get the meta enum for Setting
    QMetaEnum metaEnum = QMetaEnum::fromType<Setting>();
    Q_ASSERT(metaEnum.keyCount() == settingDataCache.size());

    // Loop through all enum values and load from file
    for (int i = 0; i < metaEnum.keyCount(); ++i) {
        Setting setting = static_cast<Setting>(metaEnum.value(i));
        SettingData &data = settingDataCache[i];
        const QString &key = getSettingKey(setting);

        QVariant newValue = settings.value(key, data.defaultValue);
        if (data.value != newValue) {
            changed = true;
            data.value = newValue;
        }
    }

    if (changed)
        emit settingsUpdated();
}

// Legacy string-based API - find setting by key and delegate to enum-based method
const QVariant SettingsManager::getSetting(const QString &key, bool defaults) const
{
    // Find the setting enum that matches this key
    for (const auto &def : settingDefinitions) {
        if (QString(def.key) == key) {
            return getSetting(def.setting, defaults);
        }
    }

    qWarning() << "Error: Invalid settings key: " + key;
    return QVariant();
}

bool SettingsManager::getBool(const QString &key, bool defaults) const
{
    auto value = getSetting(key, defaults);
    if (value.canConvert<bool>())
        return value.toBool();
    return false;
}

int SettingsManager::getInt(const QString &key, bool defaults) const
{
    auto value = getSetting(key, defaults);
    if (value.canConvert<int>())
        return value.toInt();
    return 0;
}

double SettingsManager::getDouble(const QString &key, bool defaults) const
{
    auto value = getSetting(key, defaults);
    if (value.canConvert<double>())
        return value.toDouble();
    return 0.0;
}

const QString SettingsManager::getString(const QString &key, bool defaults) const
{
    auto value = getSetting(key, defaults);
    if (value.canConvert<QString>())
        return value.toString();
    return "";
}

bool SettingsManager::isDefault(const QString &key) const
{
    // Find the setting enum that matches this key
    for (const auto &def : settingDefinitions) {
        if (QString(def.key) == key) {
            return isDefault(def.setting);
        }
    }
    return true; // Unknown keys are considered "default"
}

// Enum-based access methods
const SettingsManager::SettingData &SettingsManager::getSettingData(Setting setting) const
{
    const int index = static_cast<int>(setting);
    Q_ASSERT(index >= 0 && index < settingDataCache.size());
    return settingDataCache[index];
}

const QString &SettingsManager::getSettingKey(Setting setting)
{
    static const QString empty;
    int index = static_cast<int>(setting);
    if (index >= 0 && index < settingKeys.size()) {
        return settingKeys[index];
    }
    return empty;
}

const QVariant SettingsManager::getSetting(Setting setting, bool defaults) const
{
    const SettingData &data = getSettingData(setting);
    if (!defaults && !data.value.isNull())
        return data.value;
    return data.defaultValue;
}

bool SettingsManager::getBool(Setting setting, bool defaults) const
{
    auto value = getSetting(setting, defaults);
    if (value.canConvert<bool>())
        return value.toBool();
    return false;
}

int SettingsManager::getInt(Setting setting, bool defaults) const
{
    auto value = getSetting(setting, defaults);
    if (value.canConvert<int>())
        return value.toInt();
    return 0;
}

double SettingsManager::getDouble(Setting setting, bool defaults) const
{
    auto value = getSetting(setting, defaults);
    if (value.canConvert<double>())
        return value.toDouble();
    return 0.0;
}

const QString SettingsManager::getString(Setting setting, bool defaults) const
{
    auto value = getSetting(setting, defaults);
    if (value.canConvert<QString>())
        return value.toString();
    return "";
}

bool SettingsManager::isDefault(Setting setting) const
{
    const SettingData &data = getSettingData(setting);
    return data.value.isNull() || data.value == data.defaultValue;
}

void SettingsManager::initializeSettingDataCache()
{
    QMetaEnum metaEnum = QMetaEnum::fromType<SettingsManager::Setting>();
    int enumCount = metaEnum.keyCount();

    settingDataCache.resize(enumCount);
    settingKeys.resize(enumCount);

    // Fill vectors based on definitions
    for (const auto &def : settingDefinitions) {
        int index = static_cast<int>(def.setting);
        settingDataCache[index] = { def.defaultValue, {} };
        settingKeys[index] = def.key;
    }
}
