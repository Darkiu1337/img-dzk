#include "imageprovider.h"
#include "imagedecoder.h"
#include "imageeditor.h"
#include "mediaformats.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QRunnable>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

namespace {

class ImageDecodeResponse : public QQuickImageResponse {
public:
    ImageDecodeResponse(const QImage &immediate) : m_image(immediate) {
        QMetaObject::invokeMethod(this, [this] { emit finished(); }, Qt::QueuedConnection);
    }

    explicit ImageDecodeResponse(QObject *parent = nullptr) { Q_UNUSED(parent); }

    QQuickTextureFactory *textureFactory() const override {
        return m_image.isNull() ? nullptr : QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    QString errorString() const override { return m_error; }

    void complete(const QImage &image, const QString &error = {}) {
        m_image = image;
        m_error = error;
        emit finished();
    }

private:
    QImage m_image;
    QString m_error;
};

MediaImageProvider::DecodeCallback makeResponseCallback(ImageDecodeResponse *resp) {
    QPointer<ImageDecodeResponse> guard(resp);
    return [guard](const QImage &img, const QString &err) {
        if (!guard)
            return;
        QMetaObject::invokeMethod(
            guard,
            [guard, img, err] {
                if (guard)
                    guard->complete(img, err);
            },
            Qt::QueuedConnection);
    };
}

class MediaDecodeRunnable : public QRunnable {
public:
    MediaDecodeRunnable(MediaImageProvider *provider, QString path, QSize requestedSize,
                        bool applyIcc, bool sharedWaiters,
                        MediaImageProvider::DecodeCallback directCallback = {})
        : m_provider(provider), m_path(std::move(path)), m_requestedSize(requestedSize),
          m_applyIcc(applyIcc), m_sharedWaiters(sharedWaiters),
          m_directCallback(std::move(directCallback)) {}

    void run() override {
        DecodedImage decoded = ImageDecoder::decode(m_path, m_applyIcc, m_requestedSize);
        if (!decoded.image.isNull() && m_requestedSize.isEmpty()) {
            m_provider->insertCached(m_path, decoded.image);
        }
        if (m_sharedWaiters) {
            m_provider->finishDecode(m_path, decoded.image, decoded.error);
        } else if (m_directCallback) {
            m_directCallback(decoded.image, decoded.error);
        }
    }

private:
    MediaImageProvider *m_provider;
    QString m_path;
    QSize m_requestedSize;
    bool m_applyIcc;
    bool m_sharedWaiters;
    MediaImageProvider::DecodeCallback m_directCallback;
};

class ThumbDecodeRunnable : public QRunnable {
public:
    ThumbDecodeRunnable(QPointer<ImageDecodeResponse> response, QString path, QString mtimeKey,
                        QString cacheKey, QSize maxSize, bool useDiskCache,
                        QCache<QString, QImage> *cache, QMutex *mutex)
        : m_response(std::move(response)), m_path(std::move(path)), m_mtimeKey(std::move(mtimeKey)),
          m_cacheKey(std::move(cacheKey)), m_maxSize(maxSize), m_useDiskCache(useDiskCache),
          m_cache(cache), m_mutex(mutex) {}

    void run() override {
        const QString diskPath = ThumbImageProvider::diskCachePath(m_path, m_mtimeKey);
        QImage thumb;
        if (m_useDiskCache && QFileInfo::exists(diskPath)) {
            thumb.load(diskPath, "JPEG");
        }
        if (thumb.isNull()) {
            const MediaKind kind = MediaFormats::classifyFile(m_path);
            if (kind == MediaKind::Video) {
                VideoThumbResult res = ImageDecoder::decodeVideoThumbnail(m_path, m_maxSize);
                thumb = res.image;
            } else {
                DecodedImage res = ImageDecoder::decode(m_path, true, m_maxSize);
                thumb = res.image;
            }
            if (!thumb.isNull()) {
                if (thumb.width() > m_maxSize.width() || thumb.height() > m_maxSize.height()) {
                    thumb = thumb.scaled(m_maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                }
                if (m_useDiskCache) {
                    QDir().mkpath(QFileInfo(diskPath).absolutePath());
                    QSaveFile sf(diskPath);
                    sf.setDirectWriteFallback(false);
                    if (sf.open(QIODevice::WriteOnly)) {
                        thumb.save(&sf, "JPEG", 82);
                        sf.commit();
                    }
                }
            }
        }
        if (!thumb.isNull()) {
            QMutexLocker lock(m_mutex);
            const int costKb = std::max(1, static_cast<int>(thumb.sizeInBytes() / 1024));
            m_cache->insert(m_cacheKey, new QImage(thumb), costKb);
        }
        if (m_response) {
            QMetaObject::invokeMethod(
                m_response,
                [resp = m_response, img = std::move(thumb)]() mutable {
                    if (resp)
                        resp->complete(img, img.isNull() ? QStringLiteral("Thumbnail decode failed") : QString());
                },
                Qt::QueuedConnection);
        }
    }

private:
    QPointer<ImageDecodeResponse> m_response;
    QString m_path;
    QString m_mtimeKey;
    QString m_cacheKey;
    QSize m_maxSize;
    bool m_useDiskCache;
    QCache<QString, QImage> *m_cache;
    QMutex *m_mutex;
};

} // namespace

MediaImageProvider::MediaImageProvider(ImageEditor *editor)
    : m_editor(editor) {
    m_cache.setMaxCost(m_maxCacheMb * 1024); // 512 MB in KB
    m_pool.setMaxThreadCount(std::max(2, std::min(4, QThread::idealThreadCount())));
}

void MediaImageProvider::setColorManagement(bool enabled) {
    QMutexLocker lock(&m_mutex);
    if (m_applyIcc == enabled)
        return;
    m_applyIcc = enabled;
    m_cache.clear();
}

bool MediaImageProvider::colorManagement() const {
    QMutexLocker lock(&m_mutex);
    return m_applyIcc;
}

void MediaImageProvider::setMaxCacheMb(int mb) {
    mb = std::clamp(mb, 0, 4096);
    QMutexLocker lock(&m_mutex);
    if (m_maxCacheMb == mb)
        return;
    m_maxCacheMb = mb;
    if (mb == 0) {
        m_cache.clear();
        m_cache.setMaxCost(0);
    } else {
        m_cache.setMaxCost(mb * 1024);
    }
}

int MediaImageProvider::maxCacheMb() const {
    QMutexLocker lock(&m_mutex);
    return m_maxCacheMb;
}

int MediaImageProvider::cacheUsageKb() const {
    QMutexLocker lock(&m_mutex);
    return m_cache.totalCost();
}

void MediaImageProvider::setEditor(ImageEditor *editor) {
    m_editor = editor;
}

void MediaImageProvider::invalidatePath(const QString &path) {
    QMutexLocker lock(&m_mutex);
    m_cache.remove(path);
}

void MediaImageProvider::clearCache() {
    QMutexLocker lock(&m_mutex);
    m_cache.clear();
}

QImage MediaImageProvider::cachedImage(const QString &path) const {
    QMutexLocker lock(&m_mutex);
    if (const QImage *img = m_cache.object(path))
        return *img;
    return {};
}

void MediaImageProvider::insertCached(const QString &path, const QImage &image) {
    if (image.isNull())
        return;
    const int costKb = std::max(1, static_cast<int>(image.sizeInBytes() / 1024));
    QMutexLocker lock(&m_mutex);
    if (m_cache.maxCost() <= 0 || costKb > m_cache.maxCost() / 2)
        return; // Disabled or single gigantic image would evict the entire cache.
    m_cache.insert(path, new QImage(image), costKb);
}

void MediaImageProvider::finishDecode(const QString &path, const QImage &image, const QString &error) {
    QList<DecodeCallback> waiters;
    {
        QMutexLocker lock(&m_mutex);
        waiters = m_waiters.take(path);
    }
    for (const auto &cb : waiters) {
        if (cb)
            cb(image, error);
    }
}

QString MediaImageProvider::parseIdToPath(const QString &id) {
    // URL format: image://media/<revision>/<percentEncodedAbsolutePath>
    const int slash = id.indexOf('/');
    const QString encoded = (slash >= 0) ? id.mid(slash + 1) : id;
    return QUrl::fromPercentEncoding(encoded.toUtf8());
}

void MediaImageProvider::prefetch(const QStringList &paths) {
    bool applyIcc = true;
    {
        QMutexLocker lock(&m_mutex);
        if (m_cache.maxCost() <= 0)
            return;
        applyIcc = m_applyIcc;
    }
    for (const QString &path : paths) {
        if (path.isEmpty() || MediaFormats::isVideoExtension(QFileInfo(path).suffix()))
            continue;
        {
            QMutexLocker lock(&m_mutex);
            if (m_cache.contains(path) || m_waiters.contains(path))
                continue;
            m_waiters.insert(path, {});
        }
        auto *runnable = new MediaDecodeRunnable(this, path, {}, applyIcc, true);
        runnable->setAutoDelete(true);
        m_pool.start(runnable, -1); // Lower priority than active request
    }
}

QQuickImageResponse *MediaImageProvider::requestImageResponse(const QString &id, const QSize &requestedSize) {
    const QString path = parseIdToPath(id);
    if (m_editor && m_editor->hasActiveEditsFor(path)) {
        return new ImageDecodeResponse(m_editor->workingImage());
    }

    if (requestedSize.isEmpty()) {
        bool applyIcc = true;
        bool shouldStart = false;
        ImageDecodeResponse *response = nullptr;
        {
            QMutexLocker lock(&m_mutex);
            applyIcc = m_applyIcc;
            if (const QImage *hit = m_cache.object(path))
                return new ImageDecodeResponse(*hit);
            response = new ImageDecodeResponse();
            auto it = m_waiters.find(path);
            if (it == m_waiters.end()) {
                m_waiters.insert(path, {makeResponseCallback(response)});
                shouldStart = true;
            } else {
                it.value().append(makeResponseCallback(response));
            }
        }
        if (shouldStart) {
            auto *runnable = new MediaDecodeRunnable(this, path, {}, applyIcc, true);
            runnable->setAutoDelete(true);
            m_pool.start(runnable, 1);
        }
        return response;
    }

    bool applyIcc = true;
    {
        QMutexLocker lock(&m_mutex);
        applyIcc = m_applyIcc;
    }
    auto *response = new ImageDecodeResponse();
    auto *runnable = new MediaDecodeRunnable(
        this, path, requestedSize, applyIcc, false, makeResponseCallback(response));
    runnable->setAutoDelete(true);
    m_pool.start(runnable, 1);
    return response;
}

ThumbImageProvider::ThumbImageProvider() {
    m_cache.setMaxCost(m_maxCacheMb * 1024); // 64 MB in KB
    m_pool.setMaxThreadCount(std::max(2, std::min(4, QThread::idealThreadCount())));
}

void ThumbImageProvider::setMaxCacheMb(int mb) {
    mb = std::clamp(mb, 16, 512);
    QMutexLocker lock(&m_mutex);
    if (m_maxCacheMb == mb)
        return;
    m_maxCacheMb = mb;
    m_cache.setMaxCost(mb * 1024);
}

int ThumbImageProvider::maxCacheMb() const {
    QMutexLocker lock(&m_mutex);
    return m_maxCacheMb;
}

int ThumbImageProvider::cacheUsageKb() const {
    QMutexLocker lock(&m_mutex);
    return m_cache.totalCost();
}

void ThumbImageProvider::setDiskCacheEnabled(bool enabled) {
    QMutexLocker lock(&m_mutex);
    m_diskCacheEnabled = enabled;
}

bool ThumbImageProvider::diskCacheEnabled() const {
    QMutexLocker lock(&m_mutex);
    return m_diskCacheEnabled;
}

void ThumbImageProvider::clearMemoryCache() {
    QMutexLocker lock(&m_mutex);
    m_cache.clear();
}

qint64 ThumbImageProvider::diskCacheBytes() const {
    QDir dir(cacheDir());
    if (!dir.exists())
        return 0;
    qint64 total = 0;
    const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo &fi : entries)
        total += fi.size();
    return total;
}

qint64 ThumbImageProvider::clearDiskCache() {
    QDir dir(cacheDir());
    if (!dir.exists())
        return 0;
    qint64 freed = 0;
    const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo &fi : entries) {
        const qint64 sz = fi.size();
        if (QFile::remove(fi.absoluteFilePath()))
            freed += sz;
    }
    return freed;
}

QString ThumbImageProvider::cacheDir() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    return (base.isEmpty() ? QDir::homePath() + "/.cache/img-dzk" : base) + "/thumbs";
}

QString ThumbImageProvider::diskCachePath(const QString &path, const QString &mtimeKey) {
    const QByteArray hash = QCryptographicHash::hash(
        (path + "|" + mtimeKey).toUtf8(), QCryptographicHash::Sha256).toHex();
    return cacheDir() + "/" + QString::fromLatin1(hash) + ".jpg";
}

QQuickImageResponse *ThumbImageProvider::requestImageResponse(const QString &id, const QSize &requestedSize) {
    const int slash = id.indexOf('/');
    const QString mtimeKey = (slash >= 0) ? id.left(slash) : QStringLiteral("0");
    const QString path = QUrl::fromPercentEncoding((slash >= 0 ? id.mid(slash + 1) : id).toUtf8());
    const QString cacheKey = mtimeKey + "|" + path;

    bool useDiskCache = true;
    {
        QMutexLocker lock(&m_mutex);
        useDiskCache = m_diskCacheEnabled;
        if (const QImage *hit = m_cache.object(cacheKey))
            return new ImageDecodeResponse(*hit);
    }

    const QSize maxSize = requestedSize.isEmpty() ? QSize(220, 165) : requestedSize;
    auto *response = new ImageDecodeResponse();
    auto *runnable = new ThumbDecodeRunnable(
        response, path, mtimeKey, cacheKey, maxSize, useDiskCache, &m_cache, &m_mutex);
    runnable->setAutoDelete(true);
    m_pool.start(runnable);
    return response;
}
