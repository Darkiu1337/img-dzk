#include "tabmanager.h"

#include <QDir>
#include <QFileInfo>

TabManager::TabManager(QObject *parent) : QAbstractListModel(parent) {}

TabManager::~TabManager() {
    qDeleteAll(m_tabs);
}

int TabManager::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_tabs.size();
}

QVariant TabManager::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tabs.size())
        return {};
    const FolderTab *t = m_tabs[index.row()];
    switch (role) {
    case FolderPathRole: return t->folderPath;
    case FolderNameRole: return t->folderName;
    case FileCountRole: return t->model->count();
    case CurrentFileNameRole: return t->model->fileNameAt(t->currentIndex);
    case IsActiveRole: return index.row() == m_activeIndex;
    default: return {};
    }
}

QHash<int, QByteArray> TabManager::roleNames() const {
    return {
        {FolderPathRole, "folderPath"},
        {FolderNameRole, "folderName"},
        {FileCountRole, "fileCount"},
        {CurrentFileNameRole, "currentFileName"},
        {IsActiveRole, "isActive"},
    };
}

FolderTab *TabManager::activeTab() {
    return (m_activeIndex >= 0 && m_activeIndex < m_tabs.size()) ? m_tabs[m_activeIndex] : nullptr;
}

const FolderTab *TabManager::activeTab() const {
    return (m_activeIndex >= 0 && m_activeIndex < m_tabs.size()) ? m_tabs[m_activeIndex] : nullptr;
}

FolderTab *TabManager::tabAt(int index) {
    return (index >= 0 && index < m_tabs.size()) ? m_tabs[index] : nullptr;
}

void TabManager::setSortOptions(const QString &sortMode, bool ascending, bool recursive) {
    m_sortMode = sortMode;
    m_sortAscending = ascending;
    m_recursive = recursive;
}

void TabManager::applySortAndRecursive(const QString &sortMode, bool ascending, bool recursive) {
    const bool recChanged = (m_recursive != recursive);
    m_sortMode = sortMode;
    m_sortAscending = ascending;
    m_recursive = recursive;
    for (int i = 0; i < m_tabs.size(); ++i) {
        FolderTab *t = m_tabs[i];
        const QString keepPath = t->model->pathAt(t->currentIndex);
        if (recChanged) {
            t->lastSelectedPath = keepPath;
            t->model->loadFolder(t->folderPath, m_sortMode, m_sortAscending, m_recursive, keepPath);
        } else {
            t->model->resort(m_sortMode, m_sortAscending);
        }
        if (!keepPath.isEmpty()) {
            const int newIdx = t->model->indexOfPath(keepPath);
            t->currentIndex = (newIdx >= 0) ? newIdx : (t->model->count() > 0 ? 0 : -1);
            t->lastSelectedPath = t->model->pathAt(t->currentIndex);
        }
        notifyTabDataChanged(i);
    }
    emit activeFileChanged();
}

int TabManager::findTabByFolder(const QString &canonicalFolder) const {
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (m_tabs[i]->folderPath == canonicalFolder)
            return i;
    }
    return -1;
}

int TabManager::createTab(const QString &canonicalFolder, const QString &seedFilePath) {
    auto *tab = new FolderTab();
    tab->model = new FolderListModel(this);
    tab->folderPath = canonicalFolder;
    const QFileInfo fi(canonicalFolder);
    tab->folderName = fi.fileName().isEmpty() ? canonicalFolder : fi.fileName();

    const int newRow = m_tabs.size();
    // Connect reloaded before loadFolder so async recursive scans update selection when done.
    connect(tab->model, &FolderListModel::reloaded, this, [this, tab](const QString &) {
        const int row = m_tabs.indexOf(tab);
        if (row < 0) return;
        if (!tab->lastSelectedPath.isEmpty()) {
            const int found = tab->model->indexOfPath(tab->lastSelectedPath);
            if (found >= 0) {
                tab->currentIndex = found;
            } else if (tab->model->count() > 0) {
                tab->currentIndex = std::clamp(tab->currentIndex, 0, tab->model->count() - 1);
                tab->lastSelectedPath = tab->model->pathAt(tab->currentIndex);
            } else {
                tab->currentIndex = -1;
                tab->lastSelectedPath.clear();
            }
        } else if (tab->model->count() > 0) {
            tab->currentIndex = 0;
            tab->lastSelectedPath = tab->model->pathAt(0);
        }
        notifyTabDataChanged(row);
        if (row == m_activeIndex)
            emit activeFileChanged();
    });

    beginInsertRows(QModelIndex(), newRow, newRow);
    m_tabs.append(tab);
    endInsertRows();
    emit countChanged();

    tab->model->loadFolder(canonicalFolder, m_sortMode, m_sortAscending, m_recursive, seedFilePath);
    return newRow;
}

QPair<int, int> TabManager::openPath(const QString &path, bool resetView) {
    const QFileInfo fi(path);
    if (!fi.exists())
        return {-1, -1};

    const bool isDir = fi.isDir();
    const QString canonicalPath = fi.canonicalFilePath().isEmpty()
                                      ? fi.absoluteFilePath()
                                      : fi.canonicalFilePath();
    const QString folder = isDir ? canonicalPath : QDir::cleanPath(QFileInfo(canonicalPath).absolutePath());
    const QFileInfo dirInfo(folder);
    const QString canonicalFolder = dirInfo.canonicalFilePath().isEmpty()
                                        ? folder
                                        : dirInfo.canonicalFilePath();

    int tabIdx = findTabByFolder(canonicalFolder);
    if (tabIdx < 0) {
        tabIdx = createTab(canonicalFolder, isDir ? QString() : canonicalPath);
    }

    FolderTab *tab = m_tabs[tabIdx];
    int fileIdx = 0;
    if (isDir) {
        fileIdx = (tab->currentIndex >= 0 && tab->currentIndex < tab->model->count())
                      ? tab->currentIndex
                      : (tab->model->count() > 0 ? 0 : -1);
    } else {
        fileIdx = tab->model->indexOfPath(canonicalPath);
        if (fileIdx < 0 && !tab->model->scanning()) {
            // File may have just been created on disk.
            tab->model->reload();
            fileIdx = tab->model->indexOfPath(canonicalPath);
        }
        if (fileIdx < 0 && tab->model->count() > 0)
            fileIdx = 0;
    }

    tab->currentIndex = fileIdx;
    tab->lastSelectedPath = (!isDir && fileIdx < 0) ? canonicalPath : tab->model->pathAt(fileIdx);
    if (resetView) {
        tab->zoom = 1.0;
        tab->panX = 0.0;
        tab->panY = 0.0;
        tab->hasUserTransform = false;
    }
    const int prevActive = m_activeIndex;
    m_activeIndex = tabIdx;
    if (prevActive >= 0 && prevActive < m_tabs.size())
        notifyTabDataChanged(prevActive);
    notifyTabDataChanged(tabIdx);
    if (prevActive != m_activeIndex)
        emit activeTabChanged();
    emit activeFileChanged();
    return {tabIdx, fileIdx};
}

void TabManager::navigateActiveTabToFolder(const QString &folderPath, bool openInNewTab, bool resetView) {
    if (openInNewTab || m_tabs.isEmpty()) {
        openPath(folderPath, resetView);
        return;
    }
    const QFileInfo fi(folderPath);
    if (!fi.exists() || !fi.isDir())
        return;
    const QString canonical = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();

    // If another tab already shows this folder, just focus it.
    const int existing = findTabByFolder(canonical);
    if (existing >= 0 && existing != m_activeIndex) {
        if (resetView) {
            m_tabs[existing]->zoom = 1.0;
            m_tabs[existing]->panX = 0.0;
            m_tabs[existing]->panY = 0.0;
            m_tabs[existing]->hasUserTransform = false;
        }
        setActiveTabIndex(existing);
        return;
    }

    FolderTab *tab = activeTab();
    tab->folderPath = canonical;
    tab->folderName = fi.fileName().isEmpty() ? canonical : fi.fileName();
    tab->hasUserTransform = false;
    tab->zoom = 1.0;
    tab->panX = 0.0;
    tab->panY = 0.0;
    tab->lastSelectedPath.clear();
    tab->currentIndex = -1;
    tab->model->loadFolder(canonical, m_sortMode, m_sortAscending, m_recursive);
    if (!tab->model->scanning()) {
        tab->currentIndex = tab->model->count() > 0 ? 0 : -1;
        tab->lastSelectedPath = tab->model->pathAt(tab->currentIndex);
    }
    notifyTabDataChanged(m_activeIndex);
    emit activeTabChanged();
    emit activeFileChanged();
}

void TabManager::setActiveTabIndex(int index) {
    if (index < 0 || index >= m_tabs.size() || index == m_activeIndex)
        return;
    const int prev = m_activeIndex;
    m_activeIndex = index;
    if (prev >= 0 && prev < m_tabs.size())
        notifyTabDataChanged(prev);
    notifyTabDataChanged(m_activeIndex);
    emit activeTabChanged();
    emit activeFileChanged();
}

void TabManager::closeTab(int index) {
    if (index < 0 || index >= m_tabs.size())
        return;
    FolderTab *removed = m_tabs[index];
    beginRemoveRows(QModelIndex(), index, index);
    m_tabs.removeAt(index);
    endRemoveRows();
    delete removed;

    if (m_tabs.isEmpty()) {
        m_activeIndex = -1;
    } else if (m_activeIndex >= m_tabs.size()) {
        m_activeIndex = m_tabs.size() - 1;
    } else if (index < m_activeIndex) {
        --m_activeIndex;
    }
    if (m_activeIndex >= 0)
        notifyTabDataChanged(m_activeIndex);
    emit countChanged();
    emit activeTabChanged();
    emit activeFileChanged();
}

void TabManager::nextTab() {
    if (m_tabs.size() <= 1)
        return;
    setActiveTabIndex((m_activeIndex + 1) % m_tabs.size());
}

void TabManager::prevTab() {
    if (m_tabs.size() <= 1)
        return;
    setActiveTabIndex((m_activeIndex - 1 + m_tabs.size()) % m_tabs.size());
}

void TabManager::notifyTabDataChanged(int index) {
    if (index < 0 || index >= m_tabs.size())
        return;
    const QModelIndex mi = this->index(index);
    emit dataChanged(mi, mi);
}
