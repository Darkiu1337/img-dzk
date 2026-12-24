#pragma once

#include "mediaformats.h"

#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QHash>
#include <QTimer>
#include <atomic>
#include <memory>

// List model for all supported image and video files inside a folder.
// Single-folder scans run synchronously; recursive scans run asynchronously
// on a worker thread with pruning, cancellation, and a safety cap.
class FolderListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString folderPath READ folderPath NOTIFY folderChanged)
    Q_PROPERTY(bool recursive READ recursive NOTIFY recursiveChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int scannedCount READ scannedCount NOTIFY scanningChanged)
    Q_PROPERTY(bool truncated READ truncated NOTIFY scanningChanged)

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

    static constexpr int MaxRecursiveFiles = 25000;

    explicit FolderListModel(QObject *parent = nullptr);
    ~FolderListModel() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_entries.size(); }
    QString folderPath() const { return m_folderPath; }
    bool recursive() const { return m_recursive; }
    bool scanning() const { return m_scanning; }
    int scannedCount() const { return m_scannedCount; }
    bool truncated() const { return m_truncated; }

    void loadFolder(const QString &folderPath, const QString &sortMode, bool ascending,
                    bool recursive = false, const QString &seedFilePath = {});
    void resort(const QString &sortMode, bool ascending);
    void setRecursive(bool recursive);
    void reload();
    Q_INVOKABLE void cancelScan();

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
    void scanningChanged();
    void reloaded(const QString &folderPath);
    void truncatedWarning();

private:
    void rearmWatcher();
    void rebuildPathIndex();
    void scanSync();
    void scanAsync(const QString &seedFilePath);

    QString m_folderPath;
    QString m_sortMode = "name";
    bool m_ascending = true;
    bool m_recursive = false;
    bool m_scanning = false;
    int m_scannedCount = 0;
    bool m_truncated = false;
    quint64 m_generation = 0;
    std::shared_ptr<std::atomic<bool>> m_cancelToken;
    QList<MediaEntry> m_entries;
    QHash<QString, int> m_pathIndex;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
};
