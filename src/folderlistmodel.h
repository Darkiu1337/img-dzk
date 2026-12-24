#pragma once

#include "mediaformats.h"

#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QTimer>

// List model for all supported image and video files inside a folder.
// Single-folder by default; optional recursive scan when requested.
class FolderListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString folderPath READ folderPath NOTIFY folderChanged)
    Q_PROPERTY(bool recursive READ recursive NOTIFY recursiveChanged)

public:
    enum Roles {
        FilePathRole = Qt::UserRole + 1,
        FileNameRole,
        MediaKindRole,
        MediaKindStringRole,
        MtimeRole,
        FileSizeRole,
        ThumbUrlRole,
        IsVideoRole,
        IsAnimatedRole,
    };

    explicit FolderListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_entries.size(); }
    QString folderPath() const { return m_folderPath; }
    bool recursive() const { return m_recursive; }

    void loadFolder(const QString &folderPath, const QString &sortMode, bool ascending, bool recursive = false);
    void resort(const QString &sortMode, bool ascending);
    void setRecursive(bool recursive);
    void reload();

    Q_INVOKABLE int indexOfPath(const QString &path) const;
    Q_INVOKABLE QString pathAt(int index) const;
    Q_INVOKABLE QString fileNameAt(int index) const;
    Q_INVOKABLE qint64 mtimeAt(int index) const;
    MediaKind kindAt(int index) const;
    const MediaEntry *entryAt(int index) const;
    void removePath(const QString &path);
    void updateEntryMetadata(const QString &path);

signals:
    void countChanged();
    void folderChanged();
    void recursiveChanged();
    void reloaded(const QString &folderPath);

private:
    void rearmWatcher();
    void scan();

    QString m_folderPath;
    QString m_sortMode = "name";
    bool m_ascending = true;
    bool m_recursive = false;
    QList<MediaEntry> m_entries;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
};
