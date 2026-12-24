#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QSet>
#include <QStringList>
#include <QThreadPool>

class ImageEditor;

// Thread-safe async full-resolution image provider with LRU cache and neighbor prefetching.
class MediaImageProvider : public QQuickAsyncImageProvider {
public:
    explicit MediaImageProvider(ImageEditor *editor = nullptr);

    void setColorManagement(bool enabled);
    bool colorManagement() const;

    void setEditor(ImageEditor *editor);
    void invalidatePath(const QString &path);
    void clearCache();
    void prefetch(const QStringList &paths);

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

    static QString parseIdToPath(const QString &id);

    // Exposed so MetadataExtractor can reuse cached decoded images for histograms.
    QImage cachedImage(const QString &path) const;
    void insertCached(const QString &path, const QImage &image);

private:
    ImageEditor *m_editor = nullptr;
    mutable QMutex m_mutex;
    QCache<QString, QImage> m_cache; // cost in KB
    QSet<QString> m_inFlight;
    bool m_applyIcc = true;
    QThreadPool m_pool;
};

// Thread-safe async thumbnail provider with in-memory LRU + persistent disk cache.
class ThumbImageProvider : public QQuickAsyncImageProvider {
public:
    ThumbImageProvider();

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;
    static QString cacheDir();
    static QString diskCachePath(const QString &path, const QString &mtimeKey);

private:
    mutable QMutex m_mutex;
    QCache<QString, QImage> m_cache; // cost in KB
    QThreadPool m_pool;
};
