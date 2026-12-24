#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantMap>

// Human-editable TOML configuration stored at ~/.config/img-dzk/config.toml.
// Writes atomically via QSaveFile and reloads live on external edits.
class Config : public QObject {
    Q_OBJECT

    // [viewer]
    Q_PROPERTY(QString autoScaleMode READ autoScaleMode WRITE setAutoScaleMode NOTIFY changed)
    Q_PROPERTY(bool persistZoom READ persistZoom WRITE setPersistZoom NOTIFY changed)
    Q_PROPERTY(bool persistPan READ persistPan WRITE setPersistPan NOTIFY changed)
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY changed)
    Q_PROPERTY(bool sortAscending READ sortAscending WRITE setSortAscending NOTIFY changed)
    Q_PROPERTY(bool recursive READ recursive WRITE setRecursive NOTIFY changed)
    Q_PROPERTY(int panStepPx READ panStepPx WRITE setPanStepPx NOTIFY changed)
    Q_PROPERTY(double zoomStepFactor READ zoomStepFactor WRITE setZoomStepFactor NOTIFY changed)
    Q_PROPERTY(double pixelatedZoomThreshold READ pixelatedZoomThreshold WRITE setPixelatedZoomThreshold NOTIFY changed)
    Q_PROPERTY(QString wheelAction READ wheelAction WRITE setWheelAction NOTIFY changed)
    Q_PROPERTY(bool checkerboard READ checkerboard WRITE setCheckerboard NOTIFY changed)
    Q_PROPERTY(bool colorManagement READ colorManagement WRITE setColorManagement NOTIFY changed)
    Q_PROPERTY(bool confirmTrash READ confirmTrash WRITE setConfirmTrash NOTIFY changed)

    // [video]
    Q_PROPERTY(bool autoPlay READ autoPlay WRITE setAutoPlay NOTIFY changed)
    Q_PROPERTY(bool loopVideo READ loopVideo WRITE setLoopVideo NOTIFY changed)
    Q_PROPERTY(int seekStepSeconds READ seekStepSeconds WRITE setSeekStepSeconds NOTIFY changed)
    Q_PROPERTY(int volumeStep READ volumeStep WRITE setVolumeStep NOTIFY changed)
    Q_PROPERTY(int defaultVolume READ defaultVolume WRITE setDefaultVolume NOTIFY changed)
    Q_PROPERTY(QString hwdec READ hwdec WRITE setHwdec NOTIFY changed)

    // [interface]
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY changed)
    Q_PROPERTY(bool showTopBar READ showTopBar WRITE setShowTopBar NOTIFY changed)
    Q_PROPERTY(bool showTabBarWhenSingle READ showTabBarWhenSingle WRITE setShowTabBarWhenSingle NOTIFY changed)
    Q_PROPERTY(bool showFilmstrip READ showFilmstrip WRITE setShowFilmstrip NOTIFY changed)
    Q_PROPERTY(bool filmstripPinned READ filmstripPinned WRITE setFilmstripPinned NOTIFY changed)
    Q_PROPERTY(int filmstripAutoHideMs READ filmstripAutoHideMs WRITE setFilmstripAutoHideMs NOTIFY changed)
    Q_PROPERTY(int filmstripRevealDelayMs READ filmstripRevealDelayMs WRITE setFilmstripRevealDelayMs NOTIFY changed)
    Q_PROPERTY(bool showInfoSidebar READ showInfoSidebar WRITE setShowInfoSidebar NOTIFY changed)
    Q_PROPERTY(bool showFolderTree READ showFolderTree WRITE setShowFolderTree NOTIFY changed)
    Q_PROPERTY(int infoSidebarWidth READ infoSidebarWidth WRITE setInfoSidebarWidth NOTIFY changed)
    Q_PROPERTY(int folderTreeWidth READ folderTreeWidth WRITE setFolderTreeWidth NOTIFY changed)
    Q_PROPERTY(int filmstripHeight READ filmstripHeight WRITE setFilmstripHeight NOTIFY changed)
    Q_PROPERTY(bool showHistogram READ showHistogram WRITE setShowHistogram NOTIFY changed)

    // [cache]
    Q_PROPERTY(int imageCacheMb READ imageCacheMb WRITE setImageCacheMb NOTIFY changed)
    Q_PROPERTY(int preloadAhead READ preloadAhead WRITE setPreloadAhead NOTIFY changed)
    Q_PROPERTY(int preloadBehind READ preloadBehind WRITE setPreloadBehind NOTIFY changed)
    Q_PROPERTY(int thumbCacheMb READ thumbCacheMb WRITE setThumbCacheMb NOTIFY changed)
    Q_PROPERTY(bool diskThumbCache READ diskThumbCache WRITE setDiskThumbCache NOTIFY changed)

    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(QVariantMap keybinds READ keybinds NOTIFY keybindsChanged)

public:
    explicit Config(const QString &configPath = {}, QObject *parent = nullptr);

    QString configPath() const { return m_path; }

    QString autoScaleMode() const { return m_autoScaleMode; }
    bool persistZoom() const { return m_persistZoom; }
    bool persistPan() const { return m_persistPan; }
    QString sortMode() const { return m_sortMode; }
    bool sortAscending() const { return m_sortAscending; }
    bool recursive() const { return m_recursive; }
    int panStepPx() const { return m_panStepPx; }
    double zoomStepFactor() const { return m_zoomStepFactor; }
    double pixelatedZoomThreshold() const { return m_pixelatedZoomThreshold; }
    QString wheelAction() const { return m_wheelAction; }
    bool checkerboard() const { return m_checkerboard; }
    bool colorManagement() const { return m_colorManagement; }
    bool confirmTrash() const { return m_confirmTrash; }

    bool autoPlay() const { return m_autoPlay; }
    bool loopVideo() const { return m_loopVideo; }
    int seekStepSeconds() const { return m_seekStepSeconds; }
    int volumeStep() const { return m_volumeStep; }
    int defaultVolume() const { return m_defaultVolume; }
    QString hwdec() const { return m_hwdec; }

    QString fontFamily() const { return m_fontFamily; }
    bool showTopBar() const { return m_showTopBar; }
    bool showTabBarWhenSingle() const { return m_showTabBarWhenSingle; }
    bool showFilmstrip() const { return m_showFilmstrip; }
    bool filmstripPinned() const { return m_filmstripPinned; }
    int filmstripAutoHideMs() const { return m_filmstripAutoHideMs; }
    int filmstripRevealDelayMs() const { return m_filmstripRevealDelayMs; }
    bool showInfoSidebar() const { return m_showInfoSidebar; }
    bool showFolderTree() const { return m_showFolderTree; }
    int infoSidebarWidth() const { return m_infoSidebarWidth; }
    int folderTreeWidth() const { return m_folderTreeWidth; }
    int filmstripHeight() const { return m_filmstripHeight; }
    bool showHistogram() const { return m_showHistogram; }

    int imageCacheMb() const { return m_imageCacheMb; }
    int preloadAhead() const { return m_preloadAhead; }
    int preloadBehind() const { return m_preloadBehind; }
    int thumbCacheMb() const { return m_thumbCacheMb; }
    bool diskThumbCache() const { return m_diskThumbCache; }

    void setAutoScaleMode(const QString &v);
    void setPersistZoom(bool v);
    void setPersistPan(bool v);
    void setSortMode(const QString &v);
    void setSortAscending(bool v);
    void setRecursive(bool v);
    void setPanStepPx(int v);
    void setZoomStepFactor(double v);
    void setPixelatedZoomThreshold(double v);
    void setWheelAction(const QString &v);
    void setCheckerboard(bool v);
    void setColorManagement(bool v);
    void setConfirmTrash(bool v);

    void setAutoPlay(bool v);
    void setLoopVideo(bool v);
    void setSeekStepSeconds(int v);
    void setVolumeStep(int v);
    void setDefaultVolume(int v);
    void setHwdec(const QString &v);

    void setFontFamily(const QString &v);
    void setShowTopBar(bool v);
    void setShowTabBarWhenSingle(bool v);
    void setShowFilmstrip(bool v);
    void setFilmstripPinned(bool v);
    void setFilmstripAutoHideMs(int v);
    void setFilmstripRevealDelayMs(int v);
    void setShowInfoSidebar(bool v);
    void setShowFolderTree(bool v);
    void setInfoSidebarWidth(int v);
    void setFolderTreeWidth(int v);
    void setFilmstripHeight(int v);
    void setShowHistogram(bool v);

    void setImageCacheMb(int v);
    void setPreloadAhead(int v);
    void setPreloadBehind(int v);
    void setThumbCacheMb(int v);
    void setDiskThumbCache(bool v);

    QVariantMap keybinds() const;
    Q_INVOKABLE QString keybind(const QString &action) const;
    Q_INVOKABLE void setKeybind(const QString &action, const QString &sequence);
    Q_INVOKABLE QString defaultKeybind(const QString &action) const;
    Q_INVOKABLE void resetDefaults();
    Q_INVOKABLE void openConfigFile() const;
    Q_INVOKABLE bool save();
    bool load();

    static QHash<QString, QString> defaultKeybindMap();
    static QStringList orderedKeybindActions();
    static QString keybindLabel(const QString &action);

signals:
    void changed();
    void keybindsChanged();
    void sortChanged();
    void recursiveChanged();
    void colorManagementChanged();
    void cacheConfigChanged();

private:
    void rearmWatcher();
    void scheduleSave();
    void setDefaults();
    QString serializeToml() const;

    QString m_path;
    bool m_suppressWatch = false;
    QFileSystemWatcher m_watcher;
    QTimer m_reloadDebounce;
    QTimer m_saveDebounce;

    // [viewer]
    QString m_autoScaleMode = "fit";
    bool m_persistZoom = true;
    bool m_persistPan = true;
    QString m_sortMode = "name";
    bool m_sortAscending = true;
    bool m_recursive = false;
    int m_panStepPx = 64;
    double m_zoomStepFactor = 1.18;
    double m_pixelatedZoomThreshold = 4.0;
    QString m_wheelAction = "zoom";
    bool m_checkerboard = true;
    bool m_colorManagement = true;
    bool m_confirmTrash = false;

    // [video]
    bool m_autoPlay = true;
    bool m_loopVideo = true;
    int m_seekStepSeconds = 5;
    int m_volumeStep = 5;
    int m_defaultVolume = 100;
    QString m_hwdec = "auto-safe";

    // [interface]
    QString m_fontFamily;
    bool m_showTopBar = true;
    bool m_showTabBarWhenSingle = false;
    bool m_showFilmstrip = true;
    bool m_filmstripPinned = false;
    int m_filmstripAutoHideMs = 1200;
    int m_filmstripRevealDelayMs = 420;
    bool m_showInfoSidebar = false;
    bool m_showFolderTree = false;
    int m_infoSidebarWidth = 320;
    int m_folderTreeWidth = 250;
    int m_filmstripHeight = 104;
    bool m_showHistogram = true;

    // [cache]
    int m_imageCacheMb = 512;
    int m_preloadAhead = 3;
    int m_preloadBehind = 2;
    int m_thumbCacheMb = 64;
    bool m_diskThumbCache = true;

    QHash<QString, QString> m_keybinds;
};
