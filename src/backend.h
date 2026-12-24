#pragma once

#include "config.h"
#include "foldertreemodel.h"
#include "imageeditor.h"
#include "imageprovider.h"
#include "metadataextractor.h"
#include "portalfilepicker.h"
#include "tabmanager.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>

class Backend : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool hasFile READ hasFile NOTIFY activeFileChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY activeFileChanged)
    Q_PROPERTY(QString currentFileName READ currentFileName NOTIFY activeFileChanged)
    Q_PROPERTY(QString currentFolderPath READ currentFolderPath NOTIFY activeFileChanged)
    Q_PROPERTY(QString currentMediaKind READ currentMediaKind NOTIFY activeFileChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY activeFileChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY activeFileChanged)
    Q_PROPERTY(QString currentImageUrl READ currentImageUrl NOTIFY activeImageUrlChanged)
    Q_PROPERTY(QUrl currentFileUrl READ currentFileUrl NOTIFY activeFileChanged)
    Q_PROPERTY(QString homePath READ homePath CONSTANT)
    Q_PROPERTY(qint64 currentMtime READ currentMtime NOTIFY activeFileChanged)
    Q_PROPERTY(bool hasLoadedVideo READ hasLoadedVideo NOTIFY hasLoadedVideoChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int scannedCount READ scannedCount NOTIFY scanningChanged)

    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY viewStateChanged)
    Q_PROPERTY(double panX READ panX WRITE setPanX NOTIFY viewStateChanged)
    Q_PROPERTY(double panY READ panY WRITE setPanY NOTIFY viewStateChanged)
    Q_PROPERTY(bool hasUserTransform READ hasUserTransform WRITE setHasUserTransform NOTIFY viewStateChanged)

    Q_PROPERTY(QString toastMessage READ toastMessage NOTIFY toastChanged)
    Q_PROPERTY(bool toastVisible READ toastVisible NOTIFY toastChanged)

    Q_PROPERTY(Config *config READ config CONSTANT)
    Q_PROPERTY(TabManager *tabs READ tabs CONSTANT)
    Q_PROPERTY(FolderListModel *activeFolderModel READ activeFolderModel NOTIFY activeFolderModelChanged)
    Q_PROPERTY(FolderTreeModel *folderTree READ folderTree CONSTANT)
    Q_PROPERTY(MetadataExtractor *metadata READ metadata CONSTANT)
    Q_PROPERTY(ImageEditor *editor READ editor CONSTANT)

public:
    explicit Backend(Config *config, MediaImageProvider *mediaProvider = nullptr,
                     ThumbImageProvider *thumbProvider = nullptr, QObject *parent = nullptr);

    bool hasFile() const;
    QString currentPath() const { return m_currentPath; }
    QString currentFileName() const { return m_currentFileName; }
    QString currentFolderPath() const { return m_currentFolderPath; }
    QString currentMediaKind() const { return m_currentMediaKind; }
    int currentIndex() const;
    int totalCount() const;
    QString currentImageUrl() const;
    QUrl currentFileUrl() const;
    QString homePath() const;
    qint64 currentMtime() const { return m_currentMtime; }
    bool hasLoadedVideo() const { return m_hasLoadedVideo; }
    bool scanning() const;
    int scannedCount() const;

    double zoom() const;
    double panX() const;
    double panY() const;
    bool hasUserTransform() const;

    void setZoom(double z);
    void setPanX(double x);
    void setPanY(double y);
    void setHasUserTransform(bool v);

    QString toastMessage() const { return m_toastMessage; }
    bool toastVisible() const { return m_toastVisible; }

    Config *config() const { return m_config; }
    TabManager *tabs() { return &m_tabs; }
    FolderListModel *activeFolderModel() const;
    FolderTreeModel *folderTree() { return &m_folderTree; }
    MetadataExtractor *metadata() { return &m_metadata; }
    ImageEditor *editor() { return &m_editor; }

    Q_INVOKABLE void openPath(const QString &path);
    Q_INVOKABLE void openPaths(const QStringList &paths);
    Q_INVOKABLE void openUrl(const QString &urlString);
    Q_INVOKABLE void openFolderFromTree(const QString &folderPath, bool openInNewTab);
    Q_INVOKABLE void openFileFromTree(const QString &filePath);
    Q_INVOKABLE void nextFile();
    Q_INVOKABLE void prevFile();
    Q_INVOKABLE void firstFile();
    Q_INVOKABLE void lastFile();
    Q_INVOKABLE void selectIndex(int index);

    Q_INVOKABLE void requestOpenFile();
    Q_INVOKABLE void requestOpenFolder();
    Q_INVOKABLE void requestSaveAs();
    Q_INVOKABLE void trashCurrentFile();

    Q_INVOKABLE bool cropCurrent(int x, int y, int width, int height);
    Q_INVOKABLE bool rotateCW();
    Q_INVOKABLE bool rotateCCW();
    Q_INVOKABLE bool flipH();
    Q_INVOKABLE bool flipV();
    Q_INVOKABLE bool resizeCurrent(int width, int height);
    Q_INVOKABLE bool undoEdit();
    Q_INVOKABLE bool redoEdit();
    Q_INVOKABLE bool saveEdit();
    Q_INVOKABLE void discardEdit();
    Q_INVOKABLE void copyImage();
    Q_INVOKABLE void copyFilePath();
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE void revealInFileManager();
    Q_INVOKABLE void showToast(const QString &message, int durationMs = 2000);
    Q_INVOKABLE void setViewTransform(double zoom, double panX, double panY, bool userModified);
    Q_INVOKABLE void refreshHistogram();
    Q_INVOKABLE void cancelScan();
    Q_INVOKABLE QString cacheStatsSummary() const;
    Q_INVOKABLE void clearCaches();
    Q_INVOKABLE QVariantList keybindList() const;

signals:
    void activeFileChanged();
    void activeImageUrlChanged();
    void activeFolderModelChanged();
    void hasLoadedVideoChanged();
    void scanningChanged();
    void viewStateChanged();
    void toastChanged();
    void raiseWindowRequested();
    void resetViewRequested();
    void fileNavigated();

private:
    void syncActiveFile();
    void reconnectActiveModelSignals();
    void applyCacheConfig();
    void prefetchNeighbors();
    void refreshMetadata();

    Config *m_config;
    MediaImageProvider *m_mediaProvider;
    ThumbImageProvider *m_thumbProvider;
    QPointer<FolderListModel> m_connectedModel;
    TabManager m_tabs;
    FolderTreeModel m_folderTree;
    MetadataExtractor m_metadata;
    ImageEditor m_editor;
    PortalFilePicker m_picker;

    QString m_currentPath;
    QString m_metadataPath;
    bool m_lastShowInfoSidebar = false;
    bool m_lastShowHistogram = true;
    QString m_currentFileName;
    QString m_currentFolderPath;
    QString m_currentMediaKind = "none";
    qint64 m_currentMtime = 0;
    bool m_hasLoadedVideo = false;
    QString m_toastMessage;
    bool m_toastVisible = false;
    QTimer m_toastTimer;
};
