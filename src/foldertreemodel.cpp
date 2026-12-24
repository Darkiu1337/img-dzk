#include "foldertreemodel.h"
#include "mediaformats.h"

#include <QDir>
#include <QFileInfo>
#include <algorithm>

FolderTreeModel::FolderTreeModel(QObject *parent) : QAbstractListModel(parent) {
    m_expandedPaths.insert("/");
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
    case IsActiveFolderRole: return n.path == m_activeFolder;
    case IsSymlinkRole: return n.isSymlink;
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
    };
}

void FolderTreeModel::setRootPath(const QString &path) {
    const QString clean = QDir::cleanPath(path.isEmpty() ? "/" : path);
    if (m_rootPath == clean)
        return;
    m_rootPath = clean;
    m_expandedPaths.insert(m_rootPath);
    rebuild();
    emit rootPathChanged();
}

void FolderTreeModel::setShowHidden(bool show) {
    if (m_showHidden == show)
        return;
    m_showHidden = show;
    rebuild();
    emit showHiddenChanged();
}

bool FolderTreeModel::directoryHasSubdirs(const QString &dirPath) const {
    QDir dir(dirPath);
    QDir::Filters filters = QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable;
    if (m_showHidden)
        filters |= QDir::Hidden;
    return !dir.entryList(filters).isEmpty();
}

void FolderTreeModel::appendChildren(const QString &dirPath, int depth, QList<TreeNode> &out) {
    QDir dir(dirPath);
    QDir::Filters filters = QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable;
    if (m_showHidden)
        filters |= QDir::Hidden;
    QFileInfoList entries = dir.entryInfoList(filters);
    std::sort(entries.begin(), entries.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return MediaFormats::naturalCompare(a.fileName(), b.fileName()) < 0;
    });

    for (const QFileInfo &fi : entries) {
        TreeNode node;
        node.name = fi.fileName();
        node.path = QDir::cleanPath(fi.absoluteFilePath());
        node.depth = depth;
        node.isSymlink = fi.isSymLink();
        node.expanded = m_expandedPaths.contains(node.path);
        node.hasChildren = directoryHasSubdirs(node.path);
        out.append(node);
        if (node.expanded) {
            appendChildren(node.path, depth + 1, out);
        }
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
        root.expanded = m_expandedPaths.contains(m_rootPath);
        root.hasChildren = directoryHasSubdirs(m_rootPath);
        list.append(root);
        if (root.expanded) {
            appendChildren(m_rootPath, 1, list);
        }
    }
    beginResetModel();
    m_nodes = std::move(list);
    endResetModel();
}

void FolderTreeModel::toggleExpand(int row) {
    if (row < 0 || row >= m_nodes.size())
        return;
    const QString path = m_nodes[row].path;
    if (m_expandedPaths.contains(path))
        m_expandedPaths.remove(path);
    else
        m_expandedPaths.insert(path);
    rebuild();
}

void FolderTreeModel::revealPath(const QString &folderPath) {
    if (folderPath.isEmpty())
        return;
    const QFileInfo fi(folderPath);
    const QString target = QDir::cleanPath(fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath());
    m_activeFolder = target;

    // Ensure root encompasses the target (fall back to "/" if outside current root).
    if (m_rootPath != "/" && !target.startsWith(m_rootPath + "/") && target != m_rootPath) {
        m_rootPath = "/";
        emit rootPathChanged();
    }

    QString cur = target;
    while (!cur.isEmpty() && cur != m_rootPath) {
        const QString parent = QDir::cleanPath(QFileInfo(cur).absolutePath());
        if (parent == cur)
            break;
        m_expandedPaths.insert(parent);
        cur = parent;
    }
    m_expandedPaths.insert(m_rootPath);

    rebuild();
    emit activeFolderChanged();
    const int row = rowOfPath(target);
    if (row >= 0)
        emit pathRevealed(row);
}

int FolderTreeModel::rowOfPath(const QString &folderPath) const {
    const QString clean = QDir::cleanPath(folderPath);
    for (int i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i].path == clean)
            return i;
    }
    return -1;
}
