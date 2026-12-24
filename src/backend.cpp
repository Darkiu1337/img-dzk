#include "backend.h"
#include "mediaformats.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QUrl>
#include <QVariantMap>

Backend::Backend(Config *config, MediaImageProvider *mediaProvider,
                 ThumbImageProvider *thumbProvider, QObject *parent)
    : QObject(parent), m_config(config), m_mediaProvider(mediaProvider),
      m_thumbProvider(thumbProvider) {
    if (m_mediaProvider) {
        m_mediaProvider->setEditor(&m_editor);
        m_mediaProvider->setColorManagement(m_config->colorManagement());
    }
    applyCacheConfig();

    m_tabs.setSortOptions(m_config->sortMode(), m_config->sortAscending(), m_config->recursive());
    m_folderTree.setSortOptions(m_config->sortMode(), m_config->sortAscending());
    m_folderTree.setRootPath(QDir::homePath());

    m_toastTimer.setSingleShot(true);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] {
        m_toastVisible = false;
        emit toastChanged();
    });

    connect(&m_tabs, &TabManager::activeTabChanged, this, [this] {
        reconnectActiveModelSignals();
        emit activeFolderModelChanged();
        emit scanningChanged();
        emit viewStateChanged();
    });
    connect(&m_tabs, &TabManager::activeFileChanged, this, &Backend::syncActiveFile);

    connect(m_config, &Config::sortChanged, this, [this] {
        m_folderTree.setSortOptions(m_config->sortMode(), m_config->sortAscending());
        m_tabs.applySortAndRecursive(m_config->sortMode(), m_config->sortAscending(), m_config->recursive());
    });
    connect(m_config, &Config::recursiveChanged, this, [this] {
        m_tabs.applySortAndRecursive(m_config->sortMode(), m_config->sortAscending(), m_config->recursive());
    });
    connect(m_config, &Config::colorManagementChanged, this, [this] {
        if (m_mediaProvider) {
            m_mediaProvider->setColorManagement(m_config->colorManagement());
            emit activeImageUrlChanged();
        }
    });
    connect(m_config, &Config::cacheConfigChanged, this, [this] {
        applyCacheConfig();
        prefetchNeighbors();
    });
    m_lastShowInfoSidebar = m_config->showInfoSidebar();
    m_lastShowHistogram = m_config->showHistogram();
    connect(m_config, &Config::changed, this, [this] {
        const bool infoNow = m_config->showInfoSidebar();
        const bool histNow = m_config->showHistogram();
        const bool infoOpened = infoNow && !m_lastShowInfoSidebar;
        const bool histEnabled = histNow && !m_lastShowHistogram && infoNow;
        m_lastShowInfoSidebar = infoNow;
        m_lastShowHistogram = histNow;
        if (infoOpened && !m_currentPath.isEmpty() && m_metadataPath != m_currentPath) {
            refreshMetadata();
        } else if (histEnabled && !m_currentPath.isEmpty()) {
            refreshHistogram();
        }
    });

    connect(&m_editor, &ImageEditor::changed, this, [this] {
        emit activeImageUrlChanged();
    });
    connect(&m_editor, &ImageEditor::saved, this, [this](const QString &savedPath) {
        if (m_mediaProvider)
            m_mediaProvider->invalidatePath(savedPath);
        if (auto *tab = m_tabs.activeTab()) {
            if (savedPath == m_currentPath) {
                tab->model->updateEntryMetadata(savedPath);
            } else {
                tab->model->reload();
                const int idx = tab->model->indexOfPath(savedPath);
                if (idx >= 0) {
                    tab->currentIndex = idx;
                    tab->lastSelectedPath = savedPath;
                }
            }
        }
        syncActiveFile();
        showToast(tr("Saved %1").arg(QFileInfo(savedPath).fileName()));
    });

    connect(&m_picker, &PortalFilePicker::filesSelected, this, [this](const QStringList &paths) {
        openPaths(paths);
    });
    connect(&m_picker, &PortalFilePicker::folderSelected, this, [this](const QString &path) {
        openPath(path);
    });
    connect(&m_picker, &PortalFilePicker::savePathSelected, this, [this](const QString &path) {
        if (m_editor.save(path)) {
            if (QFileInfo(path).absolutePath() != m_currentFolderPath) {
                openPath(path);
            }
        } else {
            showToast(m_editor.lastError(), 3200);
        }
    });
    connect(&m_picker, &PortalFilePicker::error, this, [this](const QString &msg) {
        showToast(msg, 3200);
    });
}

bool Backend::hasFile() const {
    return !m_currentPath.isEmpty();
}

int Backend::currentIndex() const {
    const auto *tab = m_tabs.activeTab();
    return tab ? tab->currentIndex : -1;
}

int Backend::totalCount() const {
    const auto *tab = m_tabs.activeTab();
    return tab ? tab->model->count() : 0;
}

FolderListModel *Backend::activeFolderModel() const {
    const auto *tab = m_tabs.activeTab();
    return tab ? tab->model : nullptr;
}

bool Backend::scanning() const {
    const auto *model = activeFolderModel();
    return model && model->scanning();
}

int Backend::scannedCount() const {
    const auto *model = activeFolderModel();
    return model ? model->scannedCount() : 0;
}

void Backend::cancelScan() {
    if (auto *model = activeFolderModel())
        model->cancelScan();
}

void Backend::reconnectActiveModelSignals() {
    FolderListModel *next = activeFolderModel();
    if (m_connectedModel == next)
        return;
    if (m_connectedModel) {
        disconnect(m_connectedModel, &FolderListModel::scanningChanged, this, &Backend::scanningChanged);
        disconnect(m_connectedModel, &FolderListModel::truncatedWarning, this, nullptr);
    }
    m_connectedModel = next;
    if (m_connectedModel) {
        connect(m_connectedModel, &FolderListModel::scanningChanged, this, &Backend::scanningChanged);
        connect(m_connectedModel, &FolderListModel::truncatedWarning, this, [this] {
            showToast(tr("Showing first 25,000 files — pick a more specific folder"), 3500);
        });
    }
}

QString Backend::currentImageUrl() const {
    if (m_currentPath.isEmpty() || m_currentMediaKind == "video")
        return {};
    const QString enc = QString::fromUtf8(QUrl::toPercentEncoding(m_currentPath));
    return QString("image://media/%1-%2/%3").arg(m_editor.revision()).arg(m_currentMtime).arg(enc);
}

QUrl Backend::currentFileUrl() const {
    return m_currentPath.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_currentPath);
}

QString Backend::homePath() const {
    return QDir::homePath();
}

double Backend::zoom() const {
    const auto *tab = m_tabs.activeTab();
    return tab ? tab->zoom : 1.0;
}

double Backend::panX() const {
    const auto *tab = m_tabs.activeTab();
    return tab ? tab->panX : 0.0;
}

double Backend::panY() const {
    const auto *tab = m_tabs.activeTab();
    return tab ? tab->panY : 0.0;
}

bool Backend::hasUserTransform() const {
    const auto *tab = m_tabs.activeTab();
    return tab ? tab->hasUserTransform : false;
}

void Backend::setZoom(double z) {
    if (auto *tab = m_tabs.activeTab()) {
        if (!qFuzzyCompare(tab->zoom, z)) {
            tab->zoom = z;
            emit viewStateChanged();
        }
    }
}

void Backend::setPanX(double x) {
    if (auto *tab = m_tabs.activeTab()) {
        if (!qFuzzyCompare(tab->panX, x)) {
            tab->panX = x;
            emit viewStateChanged();
        }
    }
}

void Backend::setPanY(double y) {
    if (auto *tab = m_tabs.activeTab()) {
        if (!qFuzzyCompare(tab->panY, y)) {
            tab->panY = y;
            emit viewStateChanged();
        }
    }
}

void Backend::setHasUserTransform(bool v) {
    if (auto *tab = m_tabs.activeTab()) {
        if (tab->hasUserTransform != v) {
            tab->hasUserTransform = v;
            emit viewStateChanged();
        }
    }
}

void Backend::setViewTransform(double zoom, double panX, double panY, bool userModified) {
    if (auto *tab = m_tabs.activeTab()) {
        tab->zoom = zoom;
        tab->panX = panX;
        tab->panY = panY;
        tab->hasUserTransform = userModified;
        emit viewStateChanged();
    }
}

void Backend::syncActiveFile() {
    auto *tab = m_tabs.activeTab();
    if (!tab || tab->currentIndex < 0 || tab->currentIndex >= tab->model->count()) {
        m_currentPath.clear();
        m_currentFileName.clear();
        m_currentFolderPath = tab ? tab->folderPath : QString();
        m_currentMediaKind = "none";
        m_currentMtime = 0;
        m_metadataPath.clear();
        m_editor.setActiveFile({});
        m_metadata.clear();
        if (!m_currentFolderPath.isEmpty())
            m_folderTree.revealPath(m_currentFolderPath);
        emit activeFileChanged();
        emit activeImageUrlChanged();
        return;
    }

    const QString path = tab->model->pathAt(tab->currentIndex);
    const qint64 mtime = tab->model->mtimeAt(tab->currentIndex);
    const bool pathChanged = (path != m_currentPath);

    m_currentPath = path;
    m_currentFileName = tab->model->fileNameAt(tab->currentIndex);
    m_currentFolderPath = QFileInfo(path).absolutePath();
    m_currentMtime = mtime;

    const MediaKind kind = MediaFormats::classifyFile(path);
    m_currentMediaKind = MediaFormats::kindToString(kind);

    if (kind == MediaKind::Video && !m_hasLoadedVideo) {
        m_hasLoadedVideo = true;
        emit hasLoadedVideoChanged();
    }

    if (pathChanged) {
        m_editor.setActiveFile(path);
        m_folderTree.revealPath(path);
        refreshMetadata();
        prefetchNeighbors();
    }

    emit activeFileChanged();
    emit activeImageUrlChanged();
    emit viewStateChanged();
}

void Backend::refreshMetadata() {
    if (m_currentPath.isEmpty()) {
        m_metadataPath.clear();
        m_metadata.clear();
        return;
    }
    if (!m_config->showInfoSidebar())
        return;
    m_metadataPath = m_currentPath;
    QImage cached;
    if (m_mediaProvider && m_currentMediaKind != "video")
        cached = m_mediaProvider->cachedImage(m_currentPath);
    if (m_editor.hasActiveEditsFor(m_currentPath))
        cached = m_editor.workingImage();
    m_metadata.inspect(m_currentPath, cached, m_config->showHistogram());
}

void Backend::refreshHistogram() {
    if (m_currentPath.isEmpty() || m_currentMediaKind == "video"
        || !m_config->showInfoSidebar() || !m_config->showHistogram())
        return;
    if (m_metadataPath == m_currentPath && m_metadata.hasHistogram())
        return;
    m_metadataPath = m_currentPath;
    QImage cached;
    if (m_editor.hasActiveEditsFor(m_currentPath))
        cached = m_editor.workingImage();
    else if (m_mediaProvider)
        cached = m_mediaProvider->cachedImage(m_currentPath);
    if (!cached.isNull())
        m_metadata.inspect(m_currentPath, cached, true);
}

void Backend::applyCacheConfig() {
    if (m_mediaProvider)
        m_mediaProvider->setMaxCacheMb(m_config->imageCacheMb());
    if (m_thumbProvider) {
        m_thumbProvider->setMaxCacheMb(m_config->thumbCacheMb());
        m_thumbProvider->setDiskCacheEnabled(m_config->diskThumbCache());
    }
}

QString Backend::cacheStatsSummary() const {
    const double imgUsedMb = m_mediaProvider ? m_mediaProvider->cacheUsageKb() / 1024.0 : 0.0;
    const int imgMaxMb = m_mediaProvider ? m_mediaProvider->maxCacheMb() : m_config->imageCacheMb();
    const double thumbUsedMb = m_thumbProvider ? m_thumbProvider->cacheUsageKb() / 1024.0 : 0.0;
    const int thumbMaxMb = m_thumbProvider ? m_thumbProvider->maxCacheMb() : m_config->thumbCacheMb();
    const double diskMb = m_thumbProvider ? m_thumbProvider->diskCacheBytes() / (1024.0 * 1024.0) : 0.0;
    return QString("Image RAM: %1 / %2 MB  ·  Thumbs RAM: %3 / %4 MB  ·  Disk: %5 MB")
        .arg(QString::number(imgUsedMb, 'f', 1))
        .arg(imgMaxMb)
        .arg(QString::number(thumbUsedMb, 'f', 1))
        .arg(thumbMaxMb)
        .arg(QString::number(diskMb, 'f', 1));
}

void Backend::clearCaches() {
    qint64 freedBytes = 0;
    if (m_mediaProvider) {
        freedBytes += static_cast<qint64>(m_mediaProvider->cacheUsageKb()) * 1024;
        m_mediaProvider->clearCache();
    }
    if (m_thumbProvider) {
        freedBytes += static_cast<qint64>(m_thumbProvider->cacheUsageKb()) * 1024;
        m_thumbProvider->clearMemoryCache();
        freedBytes += m_thumbProvider->clearDiskCache();
    }
    const double freedMb = freedBytes / (1024.0 * 1024.0);
    showToast(tr("Cleared caches (%1 MB freed)").arg(QString::number(freedMb, 'f', 1)));
}

void Backend::prefetchNeighbors() {
    if (!m_mediaProvider)
        return;
    const int ahead = m_config->preloadAhead();
    const int behind = m_config->preloadBehind();
    if (ahead <= 0 && behind <= 0)
        return;
    auto *tab = m_tabs.activeTab();
    if (!tab || tab->model->count() <= 1)
        return;
    QStringList targets;
    const int n = tab->model->count();
    const int maxDist = std::max(ahead, behind);
    for (int d = 1; d <= maxDist; ++d) {
        if (d <= ahead) {
            const int idx = (tab->currentIndex + d) % n;
            if (idx != tab->currentIndex) {
                const QString p = tab->model->pathAt(idx);
                if (!p.isEmpty() && !targets.contains(p))
                    targets.append(p);
            }
        }
        if (d <= behind) {
            const int idx = ((tab->currentIndex - d) % n + n) % n;
            if (idx != tab->currentIndex) {
                const QString p = tab->model->pathAt(idx);
                if (!p.isEmpty() && !targets.contains(p))
                    targets.append(p);
            }
        }
    }
    m_mediaProvider->prefetch(targets);
}

void Backend::openPath(const QString &path) {
    if (path.isEmpty())
        return;
    const QFileInfo fi(path);
    if (!fi.exists()) {
        showToast(tr("Not found: %1").arg(path), 3000);
        return;
    }
    m_tabs.openPath(fi.absoluteFilePath());
    emit raiseWindowRequested();
}

void Backend::openPaths(const QStringList &paths) {
    bool openedAny = false;
    for (const QString &p : paths) {
        const QString clean = p.startsWith("file://") ? QUrl(p).toLocalFile() : p;
        if (!clean.isEmpty() && QFileInfo::exists(clean)) {
            m_tabs.openPath(QFileInfo(clean).absoluteFilePath());
            openedAny = true;
        }
    }
    if (openedAny)
        emit raiseWindowRequested();
}

void Backend::openUrl(const QString &urlString) {
    const QUrl url(urlString);
    if (url.isLocalFile())
        openPath(url.toLocalFile());
    else
        openPath(urlString);
}

void Backend::openFolderFromTree(const QString &folderPath, bool openInNewTab) {
    if (folderPath.isEmpty())
        return;
    m_tabs.navigateActiveTabToFolder(folderPath, openInNewTab, /*resetView=*/true);
    setViewTransform(1.0, 0.0, 0.0, false);
    emit resetViewRequested();
}

void Backend::openFileFromTree(const QString &filePath) {
    if (filePath.isEmpty())
        return;
    const QFileInfo fi(filePath);
    if (!fi.exists()) {
        showToast(tr("Not found: %1").arg(filePath), 3000);
        return;
    }
    m_tabs.openPath(fi.absoluteFilePath(), /*resetView=*/true);
    emit raiseWindowRequested();
    setViewTransform(1.0, 0.0, 0.0, false);
    emit resetViewRequested();
}

void Backend::selectIndex(int index) {
    auto *tab = m_tabs.activeTab();
    if (!tab || tab->model->count() == 0)
        return;
    const int n = tab->model->count();
    const int wrapped = ((index % n) + n) % n;
    if (wrapped == tab->currentIndex)
        return;
    tab->currentIndex = wrapped;
    tab->lastSelectedPath = tab->model->pathAt(wrapped);
    syncActiveFile();
    emit fileNavigated();
}

void Backend::nextFile() {
    if (auto *tab = m_tabs.activeTab())
        selectIndex(tab->currentIndex + 1);
}

void Backend::prevFile() {
    if (auto *tab = m_tabs.activeTab())
        selectIndex(tab->currentIndex - 1);
}

void Backend::firstFile() {
    selectIndex(0);
}

void Backend::lastFile() {
    if (auto *tab = m_tabs.activeTab())
        selectIndex(tab->model->count() - 1);
}

void Backend::requestOpenFile() {
    m_picker.openFiles(tr("Open image or video"), true);
}

void Backend::requestOpenFolder() {
    m_picker.openFolder(tr("Open folder"));
}

void Backend::requestSaveAs() {
    if (m_currentPath.isEmpty() || m_currentMediaKind == "video")
        return;
    m_picker.saveFile(tr("Save image as"), m_currentFileName, m_currentFolderPath);
}

void Backend::trashCurrentFile() {
    if (m_currentPath.isEmpty())
        return;
    const QString path = m_currentPath;
    const QString name = m_currentFileName;
    if (!QFile::moveToTrash(path)) {
        showToast(tr("Failed to move %1 to trash").arg(name), 3000);
        return;
    }
    if (m_mediaProvider)
        m_mediaProvider->invalidatePath(path);
    if (auto *tab = m_tabs.activeTab()) {
        const int idx = tab->currentIndex;
        tab->model->removePath(path);
        if (tab->model->count() == 0) {
            tab->currentIndex = -1;
            tab->lastSelectedPath.clear();
        } else {
            tab->currentIndex = std::clamp(idx, 0, tab->model->count() - 1);
            tab->lastSelectedPath = tab->model->pathAt(tab->currentIndex);
        }
    }
    syncActiveFile();
    showToast(tr("Moved %1 to trash").arg(name));
}

bool Backend::cropCurrent(int x, int y, int width, int height) {
    if (m_currentMediaKind == "video") return false;
    const QString copyPath = m_editor.cropToCopy(x, y, width, height);
    if (!copyPath.isEmpty()) {
        openPath(copyPath);
        showToast(tr("Saved cropped copy: %1").arg(QFileInfo(copyPath).fileName()), 2600);
        return true;
    }
    if (!m_editor.lastError().isEmpty())
        showToast(m_editor.lastError(), 2800);
    return false;
}

bool Backend::rotateCW() {
    if (m_currentMediaKind == "video") return false;
    const bool ok = m_editor.rotateCW();
    if (ok) refreshMetadata();
    return ok;
}

bool Backend::rotateCCW() {
    if (m_currentMediaKind == "video") return false;
    const bool ok = m_editor.rotateCCW();
    if (ok) refreshMetadata();
    return ok;
}

bool Backend::flipH() {
    if (m_currentMediaKind == "video") return false;
    const bool ok = m_editor.flipHorizontal();
    if (ok) refreshMetadata();
    return ok;
}

bool Backend::flipV() {
    if (m_currentMediaKind == "video") return false;
    const bool ok = m_editor.flipVertical();
    if (ok) refreshMetadata();
    return ok;
}

bool Backend::resizeCurrent(int width, int height) {
    if (m_currentMediaKind == "video") return false;
    const bool ok = m_editor.resize(width, height);
    if (ok) {
        refreshMetadata();
        showToast(tr("Resized to %1 × %2").arg(m_editor.imageWidth()).arg(m_editor.imageHeight()));
    }
    return ok;
}

bool Backend::undoEdit() {
    const bool ok = m_editor.undo();
    if (ok) {
        refreshMetadata();
        showToast(tr("Undo"));
    }
    return ok;
}

bool Backend::redoEdit() {
    const bool ok = m_editor.redo();
    if (ok) {
        refreshMetadata();
        showToast(tr("Redo"));
    }
    return ok;
}

bool Backend::saveEdit() {
    const bool ok = m_editor.save();
    if (!ok && !m_editor.lastError().isEmpty())
        showToast(m_editor.lastError(), 3200);
    return ok;
}

void Backend::discardEdit() {
    m_editor.discard();
    refreshMetadata();
    showToast(tr("Edits discarded"));
}

void Backend::copyImage() {
    if (m_currentPath.isEmpty() || m_currentMediaKind == "video")
        return;
    if (m_editor.copyToClipboard())
        showToast(tr("Image copied to clipboard"));
    else
        showToast(m_editor.lastError(), 2800);
}

void Backend::copyFilePath() {
    if (m_currentPath.isEmpty())
        return;
    copyText(m_currentPath);
    showToast(tr("Path copied"));
}

void Backend::copyText(const QString &text) {
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        showToast(tr("Copied"));
    }
}

void Backend::revealInFileManager() {
    if (m_currentFolderPath.isEmpty())
        return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_currentFolderPath));
}

void Backend::showToast(const QString &message, int durationMs) {
    m_toastMessage = message;
    m_toastVisible = true;
    emit toastChanged();
    m_toastTimer.start(durationMs);
}

QVariantList Backend::keybindList() const {
    QVariantList out;
    for (const QString &action : Config::orderedKeybindActions()) {
        QVariantMap m;
        m.insert("action", action);
        m.insert("label", Config::keybindLabel(action));
        m.insert("sequence", m_config->keybind(action));
        m.insert("defaultSequence", Config::defaultKeybindMap().value(action));
        out.append(m);
    }
    return out;
}
