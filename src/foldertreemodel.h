#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

// Lazy-loading flat projection of a collapsible directory + media file tree for the left sidebar.
class FolderTreeModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString rootPath READ rootPath WRITE setRootPath NOTIFY rootPathChanged)
    Q_PROPERTY(QString activeFolder READ activeFolder NOTIFY activeFolderChanged)
    Q_PROPERTY(QString activeFile READ activeFile NOTIFY activeFileChanged)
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
        IsDirRole,
        IsVideoRole,
        IsAnimatedRole,
        IsActiveFileRole,
        SizeTextRole,
        CreatedTextRole,
        ThumbUrlRole,
    };

    explicit FolderTreeModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString rootPath() const { return m_rootPath; }
    QString activeFolder() const { return m_activeFolder; }
    QString activeFile() const { return m_activeFile; }
    bool showHidden() const { return m_showHidden; }

    void setRootPath(const QString &path);
    void setShowHidden(bool show);
    void setSortOptions(const QString &sortMode, bool ascending);

    Q_INVOKABLE void toggleExpand(int row);
    Q_INVOKABLE void revealPath(const QString &path);
    Q_INVOKABLE void browseTo(const QString &folderPath, bool setAsRoot = false);
    Q_INVOKABLE int rowOfPath(const QString &path) const;

signals:
    void rootPathChanged();
    void activeFolderChanged();
    void activeFileChanged();
    void showHiddenChanged();
    void pathRevealed(int row);

private:
    struct TreeNode {
        QString name;
        QString path;
        QString sizeText;
        QString createdText;
        QString thumbUrl;
        int depth = 0;
        bool isDir = true;
        bool isVideo = false;
        bool isAnimated = false;
        bool expanded = false;
        bool hasChildren = false;
        bool isSymlink = false;
        qint64 mtimeMs = 0;
    };

    void rebuild();
    void appendChildren(const QString &dirPath, int depth, QList<TreeNode> &out);
    bool directoryHasChildren(const QString &dirPath) const;
    void emitHighlightUpdate(const QString &oldPath, const QString &newPath, int role);

    QString m_rootPath;
    QString m_activeFolder;
    QString m_activeFile;
    QString m_sortMode = "name";
    bool m_sortAscending = true;
    bool m_showHidden = false;
    QSet<QString> m_expandedPaths;
    mutable QHash<QString, bool> m_hasChildrenCache;
    QList<TreeNode> m_nodes;
};
