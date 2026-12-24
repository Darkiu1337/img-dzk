#include "foldertreemodel.h"
#include "mediaformats.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLocale>
#include <QUrl>
#include <algorithm>

FolderTreeModel::FolderTreeModel(QObject *parent) : QAbstractListModel(parent) {
    const QString home = QDir::homePath();
    m_rootPath = QDir::cleanPath(home.isEmpty() ? "/" : home);
    m_expandedPaths.insert(m_rootPath);
    rebuild();
}

int FolderTreeModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_nodes.size();
}

QVariant FolderTreeModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_nodes.size())
        return {};
    const TreeNode &n = m_nodes[index.row()];
    switch (role) {
    case NameRole: return n.name;
    case PathRole: return n.path;
    case DepthRole: return n.depth;
    case ExpandedRole: return n.expanded;
    case HasChildrenRole: return n.hasChildren;
    case IsActiveFolderRole: return n.isDir && n.path == m_activeFolder;
    case IsSymlinkRole: return n.isSymlink;
    case IsDirRole: return n.isDir;
    case IsVideoRole: return n.isVideo;
    case IsAnimatedRole: return n.isAnimated;
    case IsActiveFileRole: return !n.isDir && n.path == m_activeFile;
    case SizeTextRole: return n.sizeText;
    case CreatedTextRole: return n.createdText;
    case ThumbUrlRole: return n.thumbUrl;
    default: return {};
    }
}

QHash<int, QByteArray> FolderTreeModel::roleNames() const {
    return {
        {NameRole, "name"},
        {PathRole, "path"},
        {DepthRole, "depth"},
        {ExpandedRole, "expanded"},
        {HasChildrenRole, "hasChildren"},
        {IsActiveFolderRole, "isActiveFolder"},
        {IsSymlinkRole, "isSymlink"},
        {IsDirRole, "isDir"},
        {IsVideoRole, "isVideo"},
        {IsAnimatedRole, "isAnimated"},
        {IsActiveFileRole, "isActiveFile"},
        {SizeTextRole, "sizeText"},
        {CreatedTextRole, "createdText"},
        {ThumbUrlRole, "thumbUrl"},
    };
}

void FolderTreeModel::setRootPath(const QString &path) {
    const QString clean = QDir::cleanPath(path.isEmpty() ? QDir::homePath() : path);
    if (m_rootPath == clean)
        return;
    m_rootPath = clean.isEmpty() ? "/" : clean;
    m_expandedPaths.insert(m_rootPath);
    m_hasChildrenCache.clear();
    rebuild();
    emit rootPathChanged();
}

void FolderTreeModel::setShowHidden(bool show) {
    if (m_showHidden == show)
        return;
    m_showHidden = show;
    m_hasChildrenCache.clear();
    rebuild();
    emit showHiddenChanged();
}

void FolderTreeModel::setSortOptions(const QString &sortMode, bool ascending) {
    if (m_sortMode == sortMode && m_sortAscending == ascending)
        return;
    m_sortMode = sortMode;
    m_sortAscending = ascending;
    rebuild();
}

bool FolderTreeModel::directoryHasChildren(const QString &dirPath) const {
    if (const auto it = m_hasChildrenCache.constFind(dirPath); it != m_hasChildrenCache.constEnd())
        return it.value();
    QDir::Filters filters = QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable;
    if (m_showHidden)
        filters |= QDir::Hidden;
    QDirIterator it(dirPath, filters, QDirIterator::NoIteratorFlags);
    bool found = false;
    while (it.hasNext()) {
        it.next();
        const QFileInfo fi = it.fileInfo();
        if (fi.isDir()) {
            found = true;
            break;
        }
        if (fi.isFile() && MediaFormats::isSupportedExtension(fi.suffix())) {
            found = true;
            break;
        }
    }
    m_hasChildrenCache.insert(dirPath, found);
    return found;
}

void FolderTreeModel::appendChildren(const QString &dirPath, int depth, QList<TreeNode> &out) {
    QDir dir(dirPath);
    QDir::Filters dirFilters = QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable;
    QDir::Filters fileFilters = QDir::Files | QDir::NoDotAndDotDot | QDir::Readable;
    if (m_showHidden) {
        dirFilters |= QDir::Hidden;
        fileFilters |= QDir::Hidden;
    }

    QFileInfoList dirs = dir.entryInfoList(dirFilters);
    std::sort(dirs.begin(), dirs.end(), [this](const QFileInfo &a, const QFileInfo &b) {
        const int cmp = MediaFormats::naturalCompare(a.fileName(), b.fileName());
        return (m_sortMode == "name" && !m_sortAscending) ? (cmp > 0) : (cmp < 0);
    });

    for (const QFileInfo &fi : dirs) {
        TreeNode node;
        node.name = fi.fileName();
        node.path = QDir::cleanPath(fi.absoluteFilePath());
        node.depth = depth;
        node.isDir = true;
        node.isSymlink = fi.isSymLink();
        node.expanded = m_expandedPaths.contains(node.path);
        node.hasChildren = directoryHasChildren(node.path);
        out.append(node);
        if (node.expanded) {
            appendChildren(node.path, depth + 1, out);
        }
    }

    QFileInfoList files = dir.entryInfoList(fileFilters);
    QList<MediaEntry> mediaEntries;
    QHash<QString, bool> symlinkByPath;
    mediaEntries.reserve(files.size());
    for (const QFileInfo &fi : files) {
        if (!MediaFormats::isSupportedExtension(fi.suffix()))
            continue;
        MediaEntry e;
        e.path = QDir::cleanPath(fi.absoluteFilePath());
        e.folderPath = QDir::cleanPath(fi.absolutePath());
        e.fileName = fi.fileName();
        e.suffix = fi.suffix().toLower();
        e.size = fi.size();
        e.mtimeMs = fi.lastModified().toMSecsSinceEpoch();
        const QDateTime birth = fi.birthTime().isValid() ? fi.birthTime() : fi.lastModified();
        e.ctimeMs = birth.toMSecsSinceEpoch();
        if (fi.isSymLink())
            symlinkByPath.insert(e.path, true);
        mediaEntries.append(std::move(e));
    }
    MediaFormats::sortEntries(mediaEntries, m_sortMode, m_sortAscending, false);

    const QLocale locale;
    for (const MediaEntry &e : mediaEntries) {
        TreeNode node;
        node.name = e.fileName;
        node.path = e.path;
        node.sizeText = MediaFormats::formatFileSize(e.size);
        node.createdText = locale.toString(QDateTime::fromMSecsSinceEpoch(e.ctimeMs), QLocale::ShortFormat);
        node.thumbUrl = QString("image://thumb/%1/%2")
                            .arg(e.mtimeMs)
                            .arg(QString::fromUtf8(QUrl::toPercentEncoding(e.path)));
        node.depth = depth;
        node.isDir = false;
        node.isVideo = MediaFormats::isVideoExtension(e.suffix);
        node.isAnimated = (e.suffix == "gif" || e.suffix == "apng");
        node.isSymlink = symlinkByPath.contains(e.path);
        node.expanded = false;
        node.hasChildren = false;
        node.mtimeMs = e.mtimeMs;
        out.append(std::move(node));
    }
}

void FolderTreeModel::rebuild() {
    QList<TreeNode> list;
    QFileInfo rootInfo(m_rootPath);
    if (rootInfo.exists() && rootInfo.isDir()) {
        TreeNode root;
        root.name = (m_rootPath == "/") ? "/" : rootInfo.fileName();
        root.path = m_rootPath;
        root.depth = 0;
        root.isDir = true;
        root.expanded = m_expandedPaths.contains(m_rootPath);
        root.hasChildren = directoryHasChildren(m_rootPath);
        list.append(root);
        if (root.expanded) {
            appendChildren(m_rootPath, 1, list);
        }
    }
    beginResetModel();
    m_nodes = std::move(list);
    endResetModel();
}

void FolderTreeModel::emitHighlightUpdate(const QString &oldPath, const QString &newPath, int role) {
    if (oldPath == newPath)
        return;
    for (int i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i].path == oldPath || m_nodes[i].path == newPath) {
            const QModelIndex mi = index(i);
            emit dataChanged(mi, mi, {role});
        }
    }
}

void FolderTreeModel::toggleExpand(int row) {
    if (row < 0 || row >= m_nodes.size() || !m_nodes[row].isDir)
        return;
    const QString path = m_nodes[row].path;
    const int baseDepth = m_nodes[row].depth;
    if (m_expandedPaths.contains(path)) {
        m_expandedPaths.remove(path);
        m_nodes[row].expanded = false;
        int end = row + 1;
        while (end < m_nodes.size() && m_nodes[end].depth > baseDepth)
            ++end;
        if (end > row + 1) {
            beginRemoveRows(QModelIndex(), row + 1, end - 1);
            m_nodes.remove(row + 1, end - (row + 1));
            endRemoveRows();
        }
        emit dataChanged(index(row), index(row), {ExpandedRole});
    } else {
        m_expandedPaths.insert(path);
        m_nodes[row].expanded = true;
        m_hasChildrenCache.remove(path);
        QList<TreeNode> children;
        appendChildren(path, baseDepth + 1, children);
        if (!children.isEmpty()) {
            beginInsertRows(QModelIndex(), row + 1, row + children.size());
            m_nodes.reserve(m_nodes.size() + children.size());
            for (int i = 0; i < children.size(); ++i)
                m_nodes.insert(row + 1 + i, std::move(children[i]));
            endInsertRows();
        }
        const bool hasCh = !children.isEmpty();
        m_hasChildrenCache.insert(path, hasCh);
        m_nodes[row].hasChildren = hasCh;
        emit dataChanged(index(row), index(row), {ExpandedRole, HasChildrenRole});
    }
}

void FolderTreeModel::browseTo(const QString &folderPath, bool setAsRoot) {
    if (folderPath.isEmpty())
        return;
    const QFileInfo fi(folderPath);
    const QString target = QDir::cleanPath(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());
    if (target.isEmpty())
        return;

    bool rootChanged = false;
    if (setAsRoot) {
        if (m_rootPath != target) {
            m_rootPath = target;
            rootChanged = true;
        }
    } else if (m_rootPath != "/" && !target.startsWith(m_rootPath + "/") && target != m_rootPath) {
        m_rootPath = "/";
        rootChanged = true;
    }

    QString cur = target;
    while (!cur.isEmpty() && cur != m_rootPath) {
        m_expandedPaths.insert(cur);
        const QString parent = QDir::cleanPath(QFileInfo(cur).absolutePath());
        if (parent == cur)
            break;
        cur = parent;
    }
    m_expandedPaths.insert(m_rootPath);
    m_expandedPaths.insert(target);
    m_hasChildrenCache.clear();

    rebuild();
    if (rootChanged)
        emit rootPathChanged();
    const int row = rowOfPath(target);
    if (row >= 0)
        emit pathRevealed(row);
}

void FolderTreeModel::revealPath(const QString &path) {
    if (path.isEmpty())
        return;
    const QFileInfo fi(path);
    const QString clean = QDir::cleanPath(fi.absoluteFilePath());
    const bool isFile = fi.exists() ? fi.isFile() : !fi.isDir();
    const QString targetFolder = isFile ? QDir::cleanPath(fi.absolutePath()) : clean;
    const QString prevFolder = m_activeFolder;
    const QString prevFile = m_activeFile;

    m_activeFolder = targetFolder;
    if (isFile)
        m_activeFile = clean;

    const bool insideRoot = (m_rootPath == "/")
                            || targetFolder == m_rootPath
                            || targetFolder.startsWith(m_rootPath + "/");

    // Fast path: when switching files within an already-expanded folder, skip rebuilding the tree.
    if (isFile && insideRoot && m_expandedPaths.contains(targetFolder)) {
        const int row = rowOfPath(clean);
        if (row >= 0) {
            if (prevFolder != m_activeFolder) {
                emitHighlightUpdate(prevFolder, m_activeFolder, IsActiveFolderRole);
                emit activeFolderChanged();
            }
            if (prevFile != m_activeFile) {
                emitHighlightUpdate(prevFile, m_activeFile, IsActiveFileRole);
                emit activeFileChanged();
            }
            emit pathRevealed(row);
            return;
        }
    }

    bool rootChanged = false;
    if (!insideRoot) {
        m_rootPath = "/";
        rootChanged = true;
    }

    QString cur = targetFolder;
    while (!cur.isEmpty() && cur != m_rootPath) {
        m_expandedPaths.insert(cur);
        const QString parent = QDir::cleanPath(QFileInfo(cur).absolutePath());
        if (parent == cur)
            break;
        cur = parent;
    }
    m_expandedPaths.insert(m_rootPath);
    m_expandedPaths.insert(targetFolder);
    m_hasChildrenCache.clear();

    rebuild();
    if (rootChanged)
        emit rootPathChanged();
    if (prevFolder != m_activeFolder)
        emit activeFolderChanged();
    if (prevFile != m_activeFile)
        emit activeFileChanged();

    const int row = rowOfPath(isFile ? clean : targetFolder);
    if (row >= 0)
        emit pathRevealed(row);
}

int FolderTreeModel::rowOfPath(const QString &path) const {
    const QString clean = QDir::cleanPath(path);
    for (int i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i].path == clean)
            return i;
    }
    return -1;
}
