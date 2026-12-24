#include "folderlistmodel.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QUrl>

namespace {

MediaEntry buildEntry(const QFileInfo &fi) {
    MediaEntry e;
    e.path = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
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
    const QDateTime birth = fi.birthTime().isValid() ? fi.birthTime() : fi.metadataChangeTime();
    e.ctimeMs = birth.toMSecsSinceEpoch();
    return e;
}

} // namespace

FolderListModel::FolderListModel(QObject *parent) : QAbstractListModel(parent) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(150);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &FolderListModel::reload);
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
    case ThumbUrlRole: {
        const QString enc = QString::fromUtf8(QUrl::toPercentEncoding(e.path));
        return QString("image://thumb/%1/%2").arg(e.mtimeMs).arg(enc);
    }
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

void FolderListModel::loadFolder(const QString &folderPath, const QString &sortMode,
                                 bool ascending, bool recursive) {
    const QFileInfo fi(folderPath);
    const QString canonical = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
    m_folderPath = canonical;
    m_sortMode = sortMode;
    m_ascending = ascending;
    m_recursive = recursive;
    scan();
    rearmWatcher();
    emit folderChanged();
    emit recursiveChanged();
    emit reloaded(m_folderPath);
}

void FolderListModel::resort(const QString &sortMode, bool ascending) {
    if (m_sortMode == sortMode && m_ascending == ascending)
        return;
    m_sortMode = sortMode;
    m_ascending = ascending;
    beginResetModel();
    MediaFormats::sortEntries(m_entries, m_sortMode, m_ascending);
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
    scan();
    rearmWatcher();
    emit reloaded(m_folderPath);
}

void FolderListModel::rearmWatcher() {
    const auto paths = m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    if (!m_folderPath.isEmpty() && QFileInfo::exists(m_folderPath))
        m_watcher.addPath(m_folderPath);
}

void FolderListModel::scan() {
    QList<MediaEntry> items;
    if (!m_folderPath.isEmpty() && QFileInfo(m_folderPath).isDir()) {
        if (m_recursive) {
            QDirIterator it(m_folderPath, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                it.next();
                const QFileInfo fi = it.fileInfo();
                if (MediaFormats::isSupportedExtension(fi.suffix()))
                    items.append(buildEntry(fi));
            }
        } else {
            QDir dir(m_folderPath);
            const QFileInfoList list = dir.entryInfoList(QDir::Files | QDir::Readable | QDir::NoDotAndDotDot);
            items.reserve(list.size());
            for (const QFileInfo &fi : list) {
                if (MediaFormats::isSupportedExtension(fi.suffix()))
                    items.append(buildEntry(fi));
            }
        }
    }
    MediaFormats::sortEntries(items, m_sortMode, m_ascending);

    const int oldCount = m_entries.size();
    beginResetModel();
    m_entries = std::move(items);
    endResetModel();
    if (oldCount != m_entries.size())
        emit countChanged();
}

int FolderListModel::indexOfPath(const QString &path) const {
    if (path.isEmpty())
        return -1;
    const QFileInfo fi(path);
    const QString canonical = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].path == canonical || m_entries[i].path == path)
            return i;
    }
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
    const QModelIndex mi = index(idx);
    emit dataChanged(mi, mi, {MtimeRole, FileSizeRole, ThumbUrlRole});
}
