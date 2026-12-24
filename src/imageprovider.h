#pragma once

#include <QCache>
#include <QHash>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QQuickImageProvider>
#include <QStringList>
#include <QThreadPool>
#include <functional>

class ImageEditor;

// Thread-safe async full-resolution image provider with LRU cache and deduplicated neighbor prefetching.
class MediaImageProvider : public QQuickAsyncImageProvider {
public:
    using DecodeCallback = std::function<void(const QImage &, const QString &)>;

    explicit MediaImageProvider(ImageEditor *editor = nullptr);

    void setColorManagement(bool enabled);
    bool colorManagement() const;

    void setMaxCacheMb(int mb);
    int maxCacheMb() const;
    int cacheUsageKb() const;

    void setEditor(ImageEditor *editor);
    void invalidatePath(const QString &path);
    void clearCache();
    void prefetch(const QStringList &paths);

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

    static QString parseIdToPath(const QString &id);

    // Exposed so MetadataExtractor can reuse cached decoded images for histograms.
    QImage cachedImage(const QString &path) const;
    void insertCached(const QString &path, const QImage &image);
    void finishDecode(const QString &path, const QImage &image, const QString &error);

private:
    ImageEditor *m_editor = nullptr;
    mutable QMutex m_mutex;
    QCache<QString, QImage> m_cache; // cost in KB
    QHash<QString, QList<DecodeCallback>> m_waiters;
    int m_maxCacheMb = 512;
    bool m_applyIcc = true;
    QThreadPool m_pool;
};

// Thread-safe async thumbnail provider with in-memory LRU + persistent disk cache.
class ThumbImageProvider : public QQuickAsyncImageProvider {
public:
    ThumbImageProvider();

    void setMaxCacheMb(int mb);
    int maxCacheMb() const;
    int cacheUsageKb() const;

    void setDiskCacheEnabled(bool enabled);
    bool diskCacheEnabled() const;

    void clearMemoryCache();
    qint64 diskCacheBytes() const;
    qint64 clearDiskCache();

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;
    static QString cacheDir();
    static QString diskCachePath(const QString &path, const QString &mtimeKey);

private:
    mutable QMutex m_mutex;
    QCache<QString, QImage> m_cache; // cost in KB
    int m_maxCacheMb = 64;
    bool m_diskCacheEnabled = true;
    QThreadPool m_pool;
};

// Thread-safe cached SVG icon provider serving crisp Lucide-style stroke icons
// at image://icon/<name>/<px>/<rrggbb> without per-hover QML XML parsing.
class IconImageProvider : public QQuickImageProvider {
public:
    IconImageProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    mutable QMutex m_mutex;
    QCache<QString, QImage> m_cache; // cost in KB
};
