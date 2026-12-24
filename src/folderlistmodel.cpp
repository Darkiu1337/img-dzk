#include "folderlistmodel.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMetaObject>
#include <QPointer>
#include <QSet>
#include <QUrl>
#include <QtConcurrent>

namespace {

QString makeThumbUrl(const QString &path, qint64 mtimeMs) {
    const QString enc = QString::fromUtf8(QUrl::toPercentEncoding(path));
    return QString("image://thumb/%1/%2").arg(mtimeMs).arg(enc);
}

MediaEntry buildEntry(const QFileInfo &fi) {
    MediaEntry e;
    const QString absPath = fi.absoluteFilePath();
    e.path = fi.isSymLink() && !fi.canonicalFilePath().isEmpty() ? fi.canonicalFilePath() : absPath;
    e.folderPath = (e.path == absPath) ? fi.absolutePath() : QFileInfo(e.path).absolutePath();
    e.fileName = fi.fileName();
    e.suffix = fi.suffix().toLower();
    // Fast classification by extension for directory scanning; animated webp/gif
    // is inspected lazily when a file becomes active.
    if (MediaFormats::isVideoExtension(e.suffix))
        e.kind = MediaKind::Video;
    else if (e.suffix == "gif" || e.suffix == "apng")
        e.kind = MediaKind::AnimatedImage;
    else
        e.kind = MediaKind::StaticImage;
    e.size = fi.size();
    e.mtimeMs = fi.lastModified().toMSecsSinceEpoch();
    e.thumbUrl = makeThumbUrl(e.path, e.mtimeMs);
    const QDateTime birth = fi.birthTime().isValid() ? fi.birthTime() : fi.metadataChangeTime();
    e.ctimeMs = birth.toMSecsSinceEpoch();
    return e;
}

bool shouldSkipSubdir(const QString &absPath, const QString &name) {
    static const QSet<QString> virtualRoots{"/proc", "/sys", "/dev", "/run"};
    if (virtualRoots.contains(absPath))
        return true;
    if (name.startsWith('.'))
        return true;
    static const QSet<QString> heavyDirs{"node_modules", "__pycache__", ".git", ".cache"};
    return heavyDirs.contains(name);
}

} // namespace

FolderListModel::FolderListModel(QObject *parent)
    : QAbstractListModel(parent),
      m_cancelToken(std::make_shared<std::atomic<bool>>(false)) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(150);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &FolderListModel::reload);
}

FolderListModel::~FolderListModel() {
    if (m_cancelToken)
        m_cancelToken->store(true);
}

int FolderListModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant FolderListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return {};
    const MediaEntry &e = m_entries[index.row()];
    switch (role) {
    case FilePathRole: return e.path;
    case FileNameRole: return e.fileName;
    case MediaKindRole: return static_cast<int>(e.kind);
    case MediaKindStringRole: return MediaFormats::kindToString(e.kind);
    case MtimeRole: return e.mtimeMs;
    case FileSizeRole: return e.size;
    case ThumbUrlRole: return e.thumbUrl;
    case IsVideoRole: return e.kind == MediaKind::Video;
    case IsAnimatedRole: return e.kind == MediaKind::AnimatedImage;
    default: return {};
    }
}

QHash<int, QByteArray> FolderListModel::roleNames() const {
    return {
        {FilePathRole, "filePath"},
        {FileNameRole, "fileName"},
        {MediaKindRole, "mediaKind"},
        {MediaKindStringRole, "mediaKindString"},
        {MtimeRole, "mtime"},
        {FileSizeRole, "fileSize"},
        {ThumbUrlRole, "thumbUrl"},
        {IsVideoRole, "isVideo"},
        {IsAnimatedRole, "isAnimated"},
    };
}

void FolderListModel::cancelScan() {
    ++m_generation;
    if (m_cancelToken)
        m_cancelToken->store(true);
    m_cancelToken = std::make_shared<std::atomic<bool>>(false);
    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }
}

void FolderListModel::loadFolder(const QString &folderPath, const QString &sortMode,
                                 bool ascending, bool recursive, const QString &seedFilePath) {
    cancelScan();
    const QFileInfo fi(folderPath);
    const QString canonical = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
    m_folderPath = canonical;
    m_sortMode = sortMode;
    m_ascending = ascending;
    m_recursive = recursive;
    m_truncated = false;
    m_scannedCount = 0;

    if (m_recursive) {
        scanAsync(seedFilePath);
    } else {
        scanSync();
    }
    rearmWatcher();
    emit folderChanged();
    emit recursiveChanged();
    if (!m_recursive)
        emit reloaded(m_folderPath);
}

void FolderListModel::resort(const QString &sortMode, bool ascending) {
    if (m_sortMode == sortMode && m_ascending == ascending)
        return;
    m_sortMode = sortMode;
    m_ascending = ascending;
    beginResetModel();
    MediaFormats::sortEntries(m_entries, m_sortMode, m_ascending, m_recursive);
    rebuildPathIndex();
    endResetModel();
}

void FolderListModel::setRecursive(bool recursive) {
    if (m_recursive == recursive)
        return;
    m_recursive = recursive;
    emit recursiveChanged();
    if (!m_folderPath.isEmpty())
        reload();
}

void FolderListModel::reload() {
    if (m_folderPath.isEmpty())
        return;
    cancelScan();
    m_truncated = false;
    m_scannedCount = 0;
    if (m_recursive) {
        scanAsync({});
    } else {
        scanSync();
        emit reloaded(m_folderPath);
    }
    rearmWatcher();
}

void FolderListModel::rearmWatcher() {
    const auto paths = m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    if (!m_folderPath.isEmpty() && QFileInfo::exists(m_folderPath))
        m_watcher.addPath(m_folderPath);
}

void FolderListModel::rebuildPathIndex() {
    m_pathIndex.clear();
    m_pathIndex.reserve(m_entries.size());
    for (int i = 0; i < m_entries.size(); ++i)
        m_pathIndex.insert(m_entries[i].path, i);
}

void FolderListModel::scanSync() {
    QList<MediaEntry> items;
    if (!m_folderPath.isEmpty() && QFileInfo(m_folderPath).isDir()) {
        QDir dir(m_folderPath);
        const QFileInfoList list = dir.entryInfoList(QDir::Files | QDir::Readable | QDir::NoDotAndDotDot);
        items.reserve(list.size());
        for (const QFileInfo &fi : list) {
            if (MediaFormats::isSupportedExtension(fi.suffix()))
                items.append(buildEntry(fi));
        }
    }
    MediaFormats::sortEntries(items, m_sortMode, m_ascending, m_recursive);

    const int oldCount = m_entries.size();
    beginResetModel();
    m_entries = std::move(items);
    rebuildPathIndex();
    endResetModel();
    if (oldCount != m_entries.size())
        emit countChanged();
    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }
}

void FolderListModel::scanAsync(const QString &seedFilePath) {
    // Immediately reset entries, optionally seeding the explicitly opened file
    // so it renders without waiting for the recursive directory walk.
    QList<MediaEntry> seeded;
    if (!seedFilePath.isEmpty()) {
        const QFileInfo sfi(seedFilePath);
        if (sfi.exists() && sfi.isFile() && MediaFormats::isSupportedExtension(sfi.suffix()))
            seeded.append(buildEntry(sfi));
    }

    const int oldCount = m_entries.size();
    beginResetModel();
    m_entries = std::move(seeded);
    rebuildPathIndex();
    endResetModel();
    if (oldCount != m_entries.size())
        emit countChanged();

    m_scanning = true;
    m_scannedCount = m_entries.size();
    m_truncated = false;
    emit scanningChanged();

    const quint64 gen = m_generation;
    const auto token = m_cancelToken;
    const QString rootPath = m_folderPath;
    const QString sortMode = m_sortMode;
    const bool ascending = m_ascending;
    QPointer<FolderListModel> self(this);

    (void)QtConcurrent::run([self, gen, token, rootPath, sortMode, ascending] {
        QList<MediaEntry> items;
        bool truncated = false;

        if (!rootPath.isEmpty() && QFileInfo(rootPath).isDir()) {
            QStringList stack;
            stack.append(rootPath);
            QElapsedTimer progressTimer;
            progressTimer.start();

            while (!stack.isEmpty()) {
                if (token->load())
                    return;

                const QString currentDir = stack.takeLast();
                QDir dir(currentDir);
                const QFileInfoList entries = dir.entryInfoList(
                    QDir::Files | QDir::Dirs | QDir::Readable | QDir::NoDotAndDotDot);

                for (const QFileInfo &fi : entries) {
                    if (token->load())
                        return;

                    if (fi.isDir()) {
                        // Skip symlinks to prevent directory cycles.
                        if (fi.isSymLink())
                            continue;
                        if (shouldSkipSubdir(fi.absoluteFilePath(), fi.fileName()))
                            continue;
                        stack.append(fi.absoluteFilePath());
                    } else if (fi.isFile() && MediaFormats::isSupportedExtension(fi.suffix())) {
                        items.append(buildEntry(fi));
                        if (items.size() >= MaxRecursiveFiles) {
                            truncated = true;
                            stack.clear();
                            break;
                        }
                    }
                }

                if (progressTimer.elapsed() >= 150 && self && !token->load()) {
                    const int found = items.size();
                    progressTimer.restart();
                    QMetaObject::invokeMethod(
                        self,
                        [self, gen, token, found] {
                            if (!self || self->m_generation != gen || token->load())
                                return;
                            self->m_scannedCount = found;
                            emit self->scanningChanged();
                        },
                        Qt::QueuedConnection);
                }
            }
        }

        if (token->load())
            return;

        MediaFormats::sortEntries(items, sortMode, ascending, true);

        if (!self || token->load())
            return;

        QMetaObject::invokeMethod(
            self,
            [self, gen, token, truncated, items = std::move(items)]() mutable {
                if (!self || self->m_generation != gen || token->load())
                    return;
                const int prevCount = self->m_entries.size();
                self->beginResetModel();
                self->m_entries = std::move(items);
                self->rebuildPathIndex();
                self->endResetModel();
                self->m_scanning = false;
                self->m_scannedCount = self->m_entries.size();
                self->m_truncated = truncated;
                if (prevCount != self->m_entries.size())
                    emit self->countChanged();
                emit self->scanningChanged();
                emit self->reloaded(self->m_folderPath);
                if (truncated)
                    emit self->truncatedWarning();
            },
            Qt::QueuedConnection);
    });
}

int FolderListModel::indexOfPath(const QString &path) const {
    if (path.isEmpty())
        return -1;
    if (const auto it = m_pathIndex.constFind(path); it != m_pathIndex.constEnd())
        return it.value();
    const QFileInfo fi(path);
    const QString canonical = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
    if (const auto it = m_pathIndex.constFind(canonical); it != m_pathIndex.constEnd())
        return it.value();
    return -1;
}

QString FolderListModel::pathAt(int index) const {
    return (index >= 0 && index < m_entries.size()) ? m_entries[index].path : QString();
}

QString FolderListModel::fileNameAt(int index) const {
    return (index >= 0 && index < m_entries.size()) ? m_entries[index].fileName : QString();
}

qint64 FolderListModel::mtimeAt(int index) const {
    return (index >= 0 && index < m_entries.size()) ? m_entries[index].mtimeMs : 0;
}

MediaKind FolderListModel::kindAt(int index) const {
    return (index >= 0 && index < m_entries.size()) ? m_entries[index].kind : MediaKind::Unknown;
}

const MediaEntry *FolderListModel::entryAt(int index) const {
    return (index >= 0 && index < m_entries.size()) ? &m_entries[index] : nullptr;
}

void FolderListModel::removePath(const QString &path) {
    const int idx = indexOfPath(path);
    if (idx < 0)
        return;
    beginRemoveRows(QModelIndex(), idx, idx);
    m_entries.removeAt(idx);
    rebuildPathIndex();
    endRemoveRows();
    emit countChanged();
}

void FolderListModel::updateEntryMetadata(const QString &path) {
    const int idx = indexOfPath(path);
    if (idx < 0)
        return;
    QFileInfo fi(path);
    if (!fi.exists()) {
        removePath(path);
        return;
    }
    m_entries[idx].size = fi.size();
    m_entries[idx].mtimeMs = fi.lastModified().toMSecsSinceEpoch();
    m_entries[idx].thumbUrl = makeThumbUrl(m_entries[idx].path, m_entries[idx].mtimeMs);
    const QModelIndex mi = index(idx);
    emit dataChanged(mi, mi, {MtimeRole, FileSizeRole, ThumbUrlRole});
}
