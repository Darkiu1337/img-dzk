#include "config.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

namespace {

QString defaultConfigPath() {
    const QString cfg = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return (cfg.isEmpty() ? QDir::homePath() + "/.config" : cfg) + "/img-dzk/config.toml";
}

QString escapeTomlString(const QString &s) {
    QString out = s;
    out.replace('\\', "\\\\");
    out.replace('"', "\\\"");
    return '"' + out + '"';
}

QString stripInlineComment(const QString &line) {
    bool inQuotes = false;
    bool escaped = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (inQuotes && c == '\\') {
            escaped = true;
            continue;
        }
        if (c == '"') {
            inQuotes = !inQuotes;
            continue;
        }
        if (!inQuotes && c == '#')
            return line.left(i).trimmed();
    }
    return line.trimmed();
}

QString unquoteToml(const QString &raw) {
    if (raw.size() >= 2 && raw.startsWith('"') && raw.endsWith('"')) {
        QString out;
        out.reserve(raw.size() - 2);
        bool escaped = false;
        for (int i = 1; i < raw.size() - 1; ++i) {
            const QChar c = raw[i];
            if (escaped) {
                out.append(c);
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else {
                out.append(c);
            }
        }
        return out;
    }
    if (raw.size() >= 2 && raw.startsWith('\'') && raw.endsWith('\''))
        return raw.mid(1, raw.size() - 2);
    return raw;
}

bool parseBool(const QString &v, bool fallback) {
    if (v == "true") return true;
    if (v == "false") return false;
    return fallback;
}

} // namespace

Config::Config(const QString &configPath, QObject *parent)
    : QObject(parent),
      m_path(configPath.isEmpty() ? defaultConfigPath() : configPath) {
    setDefaults();

    m_reloadDebounce.setSingleShot(true);
    m_reloadDebounce.setInterval(120);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        if (!m_suppressWatch)
            m_reloadDebounce.start();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (!m_suppressWatch)
            m_reloadDebounce.start();
    });
    connect(&m_reloadDebounce, &QTimer::timeout, this, [this] {
        load();
        rearmWatcher();
    });

    m_saveDebounce.setSingleShot(true);
    m_saveDebounce.setInterval(250);
    connect(&m_saveDebounce, &QTimer::timeout, this, &Config::save);

    if (QFileInfo::exists(m_path)) {
        load();
    } else if (configPath.isEmpty()) {
        save();
    }
    rearmWatcher();
}

QHash<QString, QString> Config::defaultKeybindMap() {
    static const QHash<QString, QString> map{
        {"next_file", "Ctrl+Right"},
        {"prev_file", "Ctrl+Left"},
        {"first_file", "Ctrl+Home"},
        {"last_file", "Ctrl+End"},
        {"zoom_in", "+"},
        {"zoom_in_alt", "="},
        {"zoom_out", "-"},
        {"zoom_fit", "0"},
        {"zoom_fit_alt", "F"},
        {"zoom_original", "1"},
        {"zoom_fit_width", "W"},
        {"toggle_persist_zoom", "Z"},
        {"rotate_cw", "R"},
        {"rotate_ccw", "Shift+R"},
        {"flip_h", "H"},
        {"flip_v", "V"},
        {"crop", "C"},
        {"resize", "Shift+S"},
        {"save", "Ctrl+S"},
        {"save_as", "Ctrl+Shift+S"},
        {"undo", "Ctrl+Z"},
        {"redo", "Ctrl+Shift+Z"},
        {"copy_image", "Ctrl+C"},
        {"copy_path", "Ctrl+Shift+C"},
        {"trash", "Delete"},
        {"toggle_info", "I"},
        {"toggle_tree", "T"},
        {"toggle_filmstrip", "B"},
        {"toggle_fullscreen", "F11"},
        {"open_file", "Ctrl+O"},
        {"open_folder", "Ctrl+Shift+O"},
        {"close_tab", "Ctrl+W"},
        {"next_tab", "Ctrl+Tab"},
        {"prev_tab", "Ctrl+Shift+Tab"},
        {"settings", "Ctrl+,"},
        {"help", "?"},
        {"quit", "Q"},
        {"quit_alt", "Ctrl+Q"},
        {"play_pause", "Space"},
        {"mute", "M"},
        {"toggle_loop", "L"},
        {"frame_prev", ","},
        {"frame_next", "."},
        {"speed_down", "["},
        {"speed_up", "]"},
    };
    return map;
}

QStringList Config::orderedKeybindActions() {
    static const QStringList list{
        "next_file", "prev_file", "first_file", "last_file",
        "zoom_in", "zoom_in_alt", "zoom_out", "zoom_fit", "zoom_fit_alt",
        "zoom_original", "zoom_fit_width", "toggle_persist_zoom",
        "rotate_cw", "rotate_ccw", "flip_h", "flip_v", "crop", "resize",
        "save", "save_as", "undo", "redo", "copy_image", "copy_path", "trash",
        "toggle_info", "toggle_tree", "toggle_filmstrip", "toggle_fullscreen",
        "open_file", "open_folder", "close_tab", "next_tab", "prev_tab",
        "settings", "help", "quit", "quit_alt",
        "play_pause", "mute", "toggle_loop", "frame_prev", "frame_next",
        "speed_down", "speed_up",
    };
    return list;
}

QString Config::keybindLabel(const QString &action) {
    static const QHash<QString, QString> labels{
        {"next_file", "Next file"},
        {"prev_file", "Previous file"},
        {"first_file", "First file"},
        {"last_file", "Last file"},
        {"zoom_in", "Zoom in"},
        {"zoom_in_alt", "Zoom in (alt)"},
        {"zoom_out", "Zoom out"},
        {"zoom_fit", "Fit to window"},
        {"zoom_fit_alt", "Fit to window (alt)"},
        {"zoom_original", "Actual size (100%)"},
        {"zoom_fit_width", "Fit to width"},
        {"toggle_persist_zoom", "Toggle zoom lock"},
        {"rotate_cw", "Rotate 90° CW"},
        {"rotate_ccw", "Rotate 90° CCW"},
        {"flip_h", "Flip horizontal"},
        {"flip_v", "Flip vertical"},
        {"crop", "Crop"},
        {"resize", "Resize"},
        {"save", "Save"},
        {"save_as", "Save as"},
        {"undo", "Undo"},
        {"redo", "Redo"},
        {"copy_image", "Copy image"},
        {"copy_path", "Copy file path"},
        {"trash", "Move to trash"},
        {"toggle_info", "Toggle info sidebar"},
        {"toggle_tree", "Toggle folder tree"},
        {"toggle_filmstrip", "Toggle filmstrip"},
        {"toggle_fullscreen", "Fullscreen"},
        {"open_file", "Open file"},
        {"open_folder", "Open folder"},
        {"close_tab", "Close tab"},
        {"next_tab", "Next tab"},
        {"prev_tab", "Previous tab"},
        {"settings", "Settings"},
        {"help", "Shortcuts overlay"},
        {"quit", "Quit"},
        {"quit_alt", "Quit (alt)"},
        {"play_pause", "Play / pause"},
        {"mute", "Mute"},
        {"toggle_loop", "Toggle loop"},
        {"frame_prev", "Previous frame"},
        {"frame_next", "Next frame"},
        {"speed_down", "Speed down"},
        {"speed_up", "Speed up"},
    };
    return labels.value(action, action);
}

void Config::setDefaults() {
    m_autoScaleMode = "fit";
    m_persistZoom = true;
    m_persistPan = true;
    m_sortMode = "name";
    m_sortAscending = true;
    m_recursive = false;
    m_panStepPx = 64;
    m_zoomStepFactor = 1.18;
    m_pixelatedZoomThreshold = 4.0;
    m_wheelAction = "zoom";
    m_checkerboard = true;
    m_colorManagement = true;
    m_confirmTrash = false;

    m_autoPlay = true;
    m_loopVideo = true;
    m_seekStepSeconds = 5;
    m_volumeStep = 5;
    m_defaultVolume = 100;
    m_hwdec = "auto-safe";

    m_fontFamily.clear();
    m_showTopBar = true;
    m_showTabBarWhenSingle = false;
    m_showFilmstrip = true;
    m_filmstripPinned = false;
    m_filmstripAutoHideMs = 1200;
    m_filmstripRevealDelayMs = 420;
    m_showInfoSidebar = false;
    m_showFolderTree = false;
    m_infoSidebarWidth = 320;
    m_folderTreeWidth = 250;
    m_filmstripHeight = 104;
    m_showHistogram = true;

    m_imageCacheMb = 512;
    m_preloadAhead = 3;
    m_preloadBehind = 2;
    m_thumbCacheMb = 64;
    m_diskThumbCache = true;

    m_keybinds = defaultKeybindMap();
}

void Config::rearmWatcher() {
    const auto existing = m_watcher.files() + m_watcher.directories();
    if (!existing.isEmpty())
        m_watcher.removePaths(existing);
    const QString dir = QFileInfo(m_path).absolutePath();
    if (QFileInfo::exists(dir))
        m_watcher.addPath(dir);
    if (QFileInfo::exists(m_path))
        m_watcher.addPath(m_path);
}

void Config::scheduleSave() {
    m_saveDebounce.start();
}

void Config::resetDefaults() {
    const QString oldSort = m_sortMode;
    const bool oldAsc = m_sortAscending;
    const bool oldRec = m_recursive;
    const bool oldCms = m_colorManagement;
    const int oldImgCache = m_imageCacheMb;
    const int oldAhead = m_preloadAhead;
    const int oldBehind = m_preloadBehind;
    const int oldThumbCache = m_thumbCacheMb;
    const bool oldDiskThumb = m_diskThumbCache;
    setDefaults();
    emit changed();
    emit keybindsChanged();
    if (oldSort != m_sortMode || oldAsc != m_sortAscending)
        emit sortChanged();
    if (oldRec != m_recursive)
        emit recursiveChanged();
    if (oldCms != m_colorManagement)
        emit colorManagementChanged();
    if (oldImgCache != m_imageCacheMb || oldAhead != m_preloadAhead || oldBehind != m_preloadBehind
        || oldThumbCache != m_thumbCacheMb || oldDiskThumb != m_diskThumbCache)
        emit cacheConfigChanged();
    save();
}

void Config::openConfigFile() const {
    if (!QFileInfo::exists(m_path))
        const_cast<Config *>(this)->save();
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_path));
}

QVariantMap Config::keybinds() const {
    QVariantMap out;
    for (auto it = m_keybinds.constBegin(); it != m_keybinds.constEnd(); ++it)
        out.insert(it.key(), it.value());
    return out;
}

QString Config::keybind(const QString &action) const {
    return m_keybinds.value(action, defaultKeybindMap().value(action));
}

QString Config::defaultKeybind(const QString &action) const {
    return defaultKeybindMap().value(action);
}

void Config::setKeybind(const QString &action, const QString &sequence) {
    if (action.isEmpty())
        return;
    const QString clean = sequence.trimmed();
    if (m_keybinds.value(action) == clean)
        return;
    m_keybinds.insert(action, clean);
    emit keybindsChanged();
    scheduleSave();
}

void Config::setAutoScaleMode(const QString &v) {
    static const QStringList valid{"fit", "fit_width", "fit_height", "fill", "original", "shrink_only"};
    if (!valid.contains(v) || m_autoScaleMode == v) return;
    m_autoScaleMode = v;
    emit changed();
    scheduleSave();
}

void Config::setPersistZoom(bool v) {
    if (m_persistZoom == v) return;
    m_persistZoom = v;
    emit changed();
    scheduleSave();
}

void Config::setPersistPan(bool v) {
    if (m_persistPan == v) return;
    m_persistPan = v;
    emit changed();
    scheduleSave();
}

void Config::setSortMode(const QString &v) {
    static const QStringList valid{"name", "modified", "created", "size", "type"};
    if (!valid.contains(v) || m_sortMode == v) return;
    m_sortMode = v;
    emit changed();
    emit sortChanged();
    scheduleSave();
}

void Config::setSortAscending(bool v) {
    if (m_sortAscending == v) return;
    m_sortAscending = v;
    emit changed();
    emit sortChanged();
    scheduleSave();
}

void Config::setRecursive(bool v) {
    if (m_recursive == v) return;
    m_recursive = v;
    emit changed();
    emit recursiveChanged();
    scheduleSave();
}

void Config::setPanStepPx(int v) {
    v = std::clamp(v, 8, 512);
    if (m_panStepPx == v) return;
    m_panStepPx = v;
    emit changed();
    scheduleSave();
}

void Config::setZoomStepFactor(double v) {
    v = std::clamp(v, 1.02, 2.0);
    if (qFuzzyCompare(m_zoomStepFactor, v)) return;
    m_zoomStepFactor = v;
    emit changed();
    scheduleSave();
}

void Config::setPixelatedZoomThreshold(double v) {
    v = std::clamp(v, 1.0, 32.0);
    if (qFuzzyCompare(m_pixelatedZoomThreshold, v)) return;
    m_pixelatedZoomThreshold = v;
    emit changed();
    scheduleSave();
}

void Config::setWheelAction(const QString &v) {
    if ((v != "zoom" && v != "navigate") || m_wheelAction == v) return;
    m_wheelAction = v;
    emit changed();
    scheduleSave();
}

void Config::setCheckerboard(bool v) {
    if (m_checkerboard == v) return;
    m_checkerboard = v;
    emit changed();
    scheduleSave();
}

void Config::setColorManagement(bool v) {
    if (m_colorManagement == v) return;
    m_colorManagement = v;
    emit changed();
    emit colorManagementChanged();
    scheduleSave();
}

void Config::setConfirmTrash(bool v) {
    if (m_confirmTrash == v) return;
    m_confirmTrash = v;
    emit changed();
    scheduleSave();
}

void Config::setAutoPlay(bool v) {
    if (m_autoPlay == v) return;
    m_autoPlay = v;
    emit changed();
    scheduleSave();
}

void Config::setLoopVideo(bool v) {
    if (m_loopVideo == v) return;
    m_loopVideo = v;
    emit changed();
    scheduleSave();
}

void Config::setSeekStepSeconds(int v) {
    v = std::clamp(v, 1, 60);
    if (m_seekStepSeconds == v) return;
    m_seekStepSeconds = v;
    emit changed();
    scheduleSave();
}

void Config::setVolumeStep(int v) {
    v = std::clamp(v, 1, 25);
    if (m_volumeStep == v) return;
    m_volumeStep = v;
    emit changed();
    scheduleSave();
}

void Config::setDefaultVolume(int v) {
    v = std::clamp(v, 0, 130);
    if (m_defaultVolume == v) return;
    m_defaultVolume = v;
    emit changed();
    scheduleSave();
}

void Config::setHwdec(const QString &v) {
    if (v.isEmpty() || m_hwdec == v) return;
    m_hwdec = v;
    emit changed();
    scheduleSave();
}

void Config::setFontFamily(const QString &v) {
    const QString clean = v.trimmed();
    if (m_fontFamily == clean) return;
    m_fontFamily = clean;
    emit changed();
    scheduleSave();
}

void Config::setShowTopBar(bool v) {
    if (m_showTopBar == v) return;
    m_showTopBar = v;
    emit changed();
    scheduleSave();
}

void Config::setShowTabBarWhenSingle(bool v) {
    if (m_showTabBarWhenSingle == v) return;
    m_showTabBarWhenSingle = v;
    emit changed();
    scheduleSave();
}

void Config::setShowFilmstrip(bool v) {
    if (m_showFilmstrip == v) return;
    m_showFilmstrip = v;
    emit changed();
    scheduleSave();
}

void Config::setFilmstripPinned(bool v) {
    if (m_filmstripPinned == v) return;
    m_filmstripPinned = v;
    emit changed();
    scheduleSave();
}

void Config::setFilmstripAutoHideMs(int v) {
    v = std::clamp(v, 300, 15000);
    if (m_filmstripAutoHideMs == v) return;
    m_filmstripAutoHideMs = v;
    emit changed();
    scheduleSave();
}

void Config::setFilmstripRevealDelayMs(int v) {
    v = std::clamp(v, 100, 2000);
    if (m_filmstripRevealDelayMs == v) return;
    m_filmstripRevealDelayMs = v;
    emit changed();
    scheduleSave();
}

void Config::setShowInfoSidebar(bool v) {
    if (m_showInfoSidebar == v) return;
    m_showInfoSidebar = v;
    emit changed();
    scheduleSave();
}

void Config::setShowFolderTree(bool v) {
    if (m_showFolderTree == v) return;
    m_showFolderTree = v;
    emit changed();
    scheduleSave();
}

void Config::setInfoSidebarWidth(int v) {
    v = std::clamp(v, 240, 560);
    if (m_infoSidebarWidth == v) return;
    m_infoSidebarWidth = v;
    emit changed();
    scheduleSave();
}

void Config::setFolderTreeWidth(int v) {
    v = std::clamp(v, 180, 480);
    if (m_folderTreeWidth == v) return;
    m_folderTreeWidth = v;
    emit changed();
    scheduleSave();
}

void Config::setFilmstripHeight(int v) {
    v = std::clamp(v, 68, 180);
    if (m_filmstripHeight == v) return;
    m_filmstripHeight = v;
    emit changed();
    scheduleSave();
}

void Config::setShowHistogram(bool v) {
    if (m_showHistogram == v) return;
    m_showHistogram = v;
    emit changed();
    scheduleSave();
}

void Config::setImageCacheMb(int v) {
    v = std::clamp(v, 0, 4096);
    if (m_imageCacheMb == v) return;
    m_imageCacheMb = v;
    emit changed();
    emit cacheConfigChanged();
    scheduleSave();
}

void Config::setPreloadAhead(int v) {
    v = std::clamp(v, 0, 12);
    if (m_preloadAhead == v) return;
    m_preloadAhead = v;
    emit changed();
    emit cacheConfigChanged();
    scheduleSave();
}

void Config::setPreloadBehind(int v) {
    v = std::clamp(v, 0, 12);
    if (m_preloadBehind == v) return;
    m_preloadBehind = v;
    emit changed();
    emit cacheConfigChanged();
    scheduleSave();
}

void Config::setThumbCacheMb(int v) {
    v = std::clamp(v, 16, 512);
    if (m_thumbCacheMb == v) return;
    m_thumbCacheMb = v;
    emit changed();
    emit cacheConfigChanged();
    scheduleSave();
}

void Config::setDiskThumbCache(bool v) {
    if (m_diskThumbCache == v) return;
    m_diskThumbCache = v;
    emit changed();
    emit cacheConfigChanged();
    scheduleSave();
}

QString Config::serializeToml() const {
    QString out;
    out += "# img-dzk configuration — edited live (reload happens automatically)\n\n";
    out += "[viewer]\n";
    out += QString("auto_scale_mode = %1\n").arg(escapeTomlString(m_autoScaleMode));
    out += QString("persist_zoom = %1\n").arg(m_persistZoom ? "true" : "false");
    out += QString("persist_pan = %1\n").arg(m_persistPan ? "true" : "false");
    out += QString("sort_mode = %1\n").arg(escapeTomlString(m_sortMode));
    out += QString("sort_ascending = %1\n").arg(m_sortAscending ? "true" : "false");
    out += QString("recursive = %1\n").arg(m_recursive ? "true" : "false");
    out += QString("pan_step_px = %1\n").arg(m_panStepPx);
    out += QString("zoom_step_factor = %1\n").arg(QString::number(m_zoomStepFactor, 'f', 2));
    out += QString("pixelated_zoom_threshold = %1\n").arg(QString::number(m_pixelatedZoomThreshold, 'f', 1));
    out += QString("wheel_action = %1\n").arg(escapeTomlString(m_wheelAction));
    out += QString("checkerboard = %1\n").arg(m_checkerboard ? "true" : "false");
    out += QString("color_management = %1\n").arg(m_colorManagement ? "true" : "false");
    out += QString("confirm_trash = %1\n").arg(m_confirmTrash ? "true" : "false");

    out += "\n[video]\n";
    out += QString("auto_play = %1\n").arg(m_autoPlay ? "true" : "false");
    out += QString("loop_video = %1\n").arg(m_loopVideo ? "true" : "false");
    out += QString("seek_step_seconds = %1\n").arg(m_seekStepSeconds);
    out += QString("volume_step = %1\n").arg(m_volumeStep);
    out += QString("default_volume = %1\n").arg(m_defaultVolume);
    out += QString("hwdec = %1\n").arg(escapeTomlString(m_hwdec));

    out += "\n[interface]\n";
    out += QString("font_family = %1\n").arg(escapeTomlString(m_fontFamily));
    out += QString("show_top_bar = %1\n").arg(m_showTopBar ? "true" : "false");
    out += QString("show_tab_bar_when_single = %1\n").arg(m_showTabBarWhenSingle ? "true" : "false");
    out += QString("show_filmstrip = %1\n").arg(m_showFilmstrip ? "true" : "false");
    out += QString("filmstrip_pinned = %1\n").arg(m_filmstripPinned ? "true" : "false");
    out += QString("filmstrip_auto_hide_ms = %1\n").arg(m_filmstripAutoHideMs);
    out += QString("filmstrip_reveal_delay_ms = %1\n").arg(m_filmstripRevealDelayMs);
    out += QString("show_info_sidebar = %1\n").arg(m_showInfoSidebar ? "true" : "false");
    out += QString("show_folder_tree = %1\n").arg(m_showFolderTree ? "true" : "false");
    out += QString("info_sidebar_width = %1\n").arg(m_infoSidebarWidth);
    out += QString("folder_tree_width = %1\n").arg(m_folderTreeWidth);
    out += QString("filmstrip_height = %1\n").arg(m_filmstripHeight);
    out += QString("show_histogram = %1\n").arg(m_showHistogram ? "true" : "false");

    out += "\n[cache]\n";
    out += QString("image_cache_mb = %1\n").arg(m_imageCacheMb);
    out += QString("preload_ahead = %1\n").arg(m_preloadAhead);
    out += QString("preload_behind = %1\n").arg(m_preloadBehind);
    out += QString("thumb_cache_mb = %1\n").arg(m_thumbCacheMb);
    out += QString("disk_thumb_cache = %1\n").arg(m_diskThumbCache ? "true" : "false");

    out += "\n[keybinds]\n";
    for (const QString &action : orderedKeybindActions()) {
        out += QString("%1 = %2\n").arg(action, escapeTomlString(m_keybinds.value(action)));
    }
    return out;
}

bool Config::save() {
    const QString dirPath = QFileInfo(m_path).absolutePath();
    QDir().mkpath(dirPath);

    m_suppressWatch = true;
    QSaveFile file(m_path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_suppressWatch = false;
        return false;
    }
    file.write(serializeToml().toUtf8());
    const bool ok = file.commit();
    rearmWatcher();
    QTimer::singleShot(150, this, [this] { m_suppressWatch = false; });
    return ok;
}

bool Config::load() {
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    const QString oldSort = m_sortMode;
    const bool oldAsc = m_sortAscending;
    const bool oldRec = m_recursive;
    const bool oldCms = m_colorManagement;
    const int oldImgCache = m_imageCacheMb;
    const int oldAhead = m_preloadAhead;
    const int oldBehind = m_preloadBehind;
    const int oldThumbCache = m_thumbCacheMb;
    const bool oldDiskThumb = m_diskThumbCache;
    const auto oldKeys = m_keybinds;

    QString section;
    static const QRegularExpression sectionRe(R"re(^\[([a-zA-Z0-9_.-]+)\]$)re");
    static const QRegularExpression kvRe(R"re(^([a-zA-Z0-9_.-]+)\s*=\s*(.+)$)re");

    while (!file.atEnd()) {
        const QString line = stripInlineComment(QString::fromUtf8(file.readLine()));
        if (line.isEmpty())
            continue;
        const auto secMatch = sectionRe.match(line);
        if (secMatch.hasMatch()) {
            section = secMatch.captured(1);
            continue;
        }
        const auto kvMatch = kvRe.match(line);
        if (!kvMatch.hasMatch())
            continue;
        const QString key = kvMatch.captured(1);
        const QString rawVal = kvMatch.captured(2).trimmed();
        const QString strVal = unquoteToml(rawVal);

        if (section == "viewer") {
            if (key == "auto_scale_mode") m_autoScaleMode = strVal;
            else if (key == "persist_zoom") m_persistZoom = parseBool(rawVal, m_persistZoom);
            else if (key == "persist_pan") m_persistPan = parseBool(rawVal, m_persistPan);
            else if (key == "sort_mode") m_sortMode = strVal;
            else if (key == "sort_ascending") m_sortAscending = parseBool(rawVal, m_sortAscending);
            else if (key == "recursive") m_recursive = parseBool(rawVal, m_recursive);
            else if (key == "pan_step_px") m_panStepPx = std::clamp(rawVal.toInt(), 8, 512);
            else if (key == "zoom_step_factor") m_zoomStepFactor = std::clamp(rawVal.toDouble(), 1.02, 2.0);
            else if (key == "pixelated_zoom_threshold") m_pixelatedZoomThreshold = std::clamp(rawVal.toDouble(), 1.0, 32.0);
            else if (key == "wheel_action" && (strVal == "zoom" || strVal == "navigate")) m_wheelAction = strVal;
            else if (key == "checkerboard") m_checkerboard = parseBool(rawVal, m_checkerboard);
            else if (key == "color_management") m_colorManagement = parseBool(rawVal, m_colorManagement);
            else if (key == "confirm_trash") m_confirmTrash = parseBool(rawVal, m_confirmTrash);
        } else if (section == "video") {
            if (key == "auto_play") m_autoPlay = parseBool(rawVal, m_autoPlay);
            else if (key == "loop_video") m_loopVideo = parseBool(rawVal, m_loopVideo);
            else if (key == "seek_step_seconds") m_seekStepSeconds = std::clamp(rawVal.toInt(), 1, 60);
            else if (key == "volume_step") m_volumeStep = std::clamp(rawVal.toInt(), 1, 25);
            else if (key == "default_volume") m_defaultVolume = std::clamp(rawVal.toInt(), 0, 130);
            else if (key == "hwdec" && !strVal.isEmpty()) m_hwdec = strVal;
        } else if (section == "interface") {
            if (key == "font_family") m_fontFamily = strVal.trimmed();
            else if (key == "show_top_bar") m_showTopBar = parseBool(rawVal, m_showTopBar);
            else if (key == "show_tab_bar_when_single") m_showTabBarWhenSingle = parseBool(rawVal, m_showTabBarWhenSingle);
            else if (key == "show_filmstrip") m_showFilmstrip = parseBool(rawVal, m_showFilmstrip);
            else if (key == "filmstrip_pinned") m_filmstripPinned = parseBool(rawVal, m_filmstripPinned);
            else if (key == "filmstrip_auto_hide_ms") m_filmstripAutoHideMs = std::clamp(rawVal.toInt(), 300, 15000);
            else if (key == "filmstrip_reveal_delay_ms") m_filmstripRevealDelayMs = std::clamp(rawVal.toInt(), 100, 2000);
            else if (key == "show_info_sidebar") m_showInfoSidebar = parseBool(rawVal, m_showInfoSidebar);
            else if (key == "show_folder_tree") m_showFolderTree = parseBool(rawVal, m_showFolderTree);
            else if (key == "info_sidebar_width") m_infoSidebarWidth = std::clamp(rawVal.toInt(), 240, 560);
            else if (key == "folder_tree_width") m_folderTreeWidth = std::clamp(rawVal.toInt(), 180, 480);
            else if (key == "filmstrip_height") m_filmstripHeight = std::clamp(rawVal.toInt(), 68, 180);
            else if (key == "show_histogram") m_showHistogram = parseBool(rawVal, m_showHistogram);
        } else if (section == "cache") {
            if (key == "image_cache_mb") m_imageCacheMb = std::clamp(rawVal.toInt(), 0, 4096);
            else if (key == "preload_ahead") m_preloadAhead = std::clamp(rawVal.toInt(), 0, 12);
            else if (key == "preload_behind") m_preloadBehind = std::clamp(rawVal.toInt(), 0, 12);
            else if (key == "thumb_cache_mb") m_thumbCacheMb = std::clamp(rawVal.toInt(), 16, 512);
            else if (key == "disk_thumb_cache") m_diskThumbCache = parseBool(rawVal, m_diskThumbCache);
        } else if (section == "keybinds") {
            m_keybinds.insert(key, strVal);
        }
    }

    emit changed();
    if (oldKeys != m_keybinds)
        emit keybindsChanged();
    if (oldSort != m_sortMode || oldAsc != m_sortAscending)
        emit sortChanged();
    if (oldRec != m_recursive)
        emit recursiveChanged();
    if (oldCms != m_colorManagement)
        emit colorManagementChanged();
    if (oldImgCache != m_imageCacheMb || oldAhead != m_preloadAhead || oldBehind != m_preloadBehind
        || oldThumbCache != m_thumbCacheMb || oldDiskThumb != m_diskThumbCache)
        emit cacheConfigChanged();
    return true;
}
