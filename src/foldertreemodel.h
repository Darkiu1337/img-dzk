#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QSet>
#include <QString>

// Lazy-loading flat projection of a collapsible directory tree for the left sidebar.
class FolderTreeModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString rootPath READ rootPath WRITE setRootPath NOTIFY rootPathChanged)
    Q_PROPERTY(QString activeFolder READ activeFolder NOTIFY activeFolderChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        PathRole,
        DepthRole,
        ExpandedRole,
        HasChildrenRole,
        IsActiveFolderRole,
        IsSymlinkRole,
    };

    explicit FolderTreeModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString rootPath() const { return m_rootPath; }
    QString activeFolder() const { return m_activeFolder; }
    bool showHidden() const { return m_showHidden; }

    void setRootPath(const QString &path);
    void setShowHidden(bool show);

    Q_INVOKABLE void toggleExpand(int row);
    Q_INVOKABLE void revealPath(const QString &folderPath);
    Q_INVOKABLE int rowOfPath(const QString &folderPath) const;

signals:
    void rootPathChanged();
    void activeFolderChanged();
    void showHiddenChanged();
    void pathRevealed(int row);

private:
    struct TreeNode {
        QString name;
        QString path;
        int depth = 0;
        bool expanded = false;
        bool hasChildren = false;
        bool isSymlink = false;
    };

    void rebuild();
    void appendChildren(const QString &dirPath, int depth, QList<TreeNode> &out);
    bool directoryHasSubdirs(const QString &dirPath) const;

    QString m_rootPath = "/";
    QString m_activeFolder;
    bool m_showHidden = false;
    QSet<QString> m_expandedPaths;
    QList<TreeNode> m_nodes;
};
