#pragma once

#include "folderlistmodel.h"

#include <QAbstractListModel>
#include <QList>
#include <QString>

struct FolderTab {
    FolderListModel *model = nullptr;
    QString folderPath;
    QString folderName;
    int currentIndex = -1;
    double zoom = 1.0;
    double panX = 0.0;
    double panY = 0.0;
    bool hasUserTransform = false;
    QString lastSelectedPath;
};

// Smart folder-based tab manager:
// - Opening a file from an already-open folder switches to that tab and jumps to the file.
// - Opening a file from a different folder opens a new tab in the same window.
class TabManager : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int activeTabIndex READ activeTabIndex WRITE setActiveTabIndex NOTIFY activeTabChanged)

public:
    enum Roles {
        FolderPathRole = Qt::UserRole + 1,
        FolderNameRole,
        FileCountRole,
        CurrentFileNameRole,
        IsActiveRole,
    };

    explicit TabManager(QObject *parent = nullptr);
    ~TabManager() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_tabs.size(); }
    int activeTabIndex() const { return m_activeIndex; }
    FolderTab *activeTab();
    const FolderTab *activeTab() const;
    FolderTab *tabAt(int index);

    void setSortOptions(const QString &sortMode, bool ascending, bool recursive);
    void applySortAndRecursive(const QString &sortMode, bool ascending, bool recursive);

    // Returns {tabIndex, fileIndex}.
    QPair<int, int> openPath(const QString &path, bool resetView = false);
    void navigateActiveTabToFolder(const QString &folderPath, bool openInNewTab, bool resetView = false);

    Q_INVOKABLE void setActiveTabIndex(int index);
    Q_INVOKABLE void closeTab(int index);
    Q_INVOKABLE void nextTab();
    Q_INVOKABLE void prevTab();

signals:
    void countChanged();
    void activeTabChanged();
    void activeFileChanged();

private:
    int findTabByFolder(const QString &canonicalFolder) const;
    int createTab(const QString &canonicalFolder, const QString &seedFilePath = {});
    void notifyTabDataChanged(int index);

    QList<FolderTab *> m_tabs;
    int m_activeIndex = -1;
    QString m_sortMode = "name";
    bool m_sortAscending = true;
    bool m_recursive = false;
};
