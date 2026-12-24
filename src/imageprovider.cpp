#include "imageprovider.h"
#include "imagedecoder.h"
#include "imageeditor.h"
#include "mediaformats.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QPointer>
#include <QRunnable>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSvgRenderer>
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

namespace {

const QHash<QString, QByteArray> &iconPaths() {
    static const QHash<QString, QByteArray> paths{
        {"sidebar-left", "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M9 3v18'/>"},
        {"sidebar-right", "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M15 3v18'/>"},
        {"filmstrip", "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M3 15h18'/><path d='M9 15v6'/><path d='M15 15v6'/>"},
        {"folder-open", "<path d='m6 14 1.5-2.9A2 2 0 0 1 9.24 10H20a2 2 0 0 1 1.94 2.5l-1.54 6a2 2 0 0 1-1.95 1.5H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h3.9a2 2 0 0 1 1.69.9l.81 1.2a2 2 0 0 0 1.67.9H18a2 2 0 0 1 2 2v2'/>"},
        {"folder", "<path d='M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z'/>"},
        {"image", "<rect x='3' y='3' width='18' height='18' rx='2'/><circle cx='9' cy='9' r='2'/><path d='m21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21'/>"},
        {"film", "<rect x='2' y='2' width='20' height='20' rx='2.18'/><path d='M7 2v20M17 2v20M2 12h20M2 7h5M2 17h5M17 17h5M17 7h5'/>"},
        {"sparkles", "<path d='m12 3-1.9 5.8a2 2 0 0 1-1.3 1.3L3 12l5.8 1.9a2 2 0 0 1 1.3 1.3L12 21l1.9-5.8a2 2 0 0 1 1.3-1.3L21 12l-5.8-1.9a2 2 0 0 1-1.3-1.3Z'/>"},
        {"crop", "<path d='M6 2v14a2 2 0 0 0 2 2h14'/><path d='M18 22V8a2 2 0 0 0-2-2H2'/>"},
        {"rotate-cw", "<path d='M21 12a9 9 0 1 1-9-9c2.52 0 4.93 1 6.74 2.74L21 8'/><path d='M21 3v5h-5'/>"},
        {"flip-h", "<path d='m3 7 5 5-5 5V7'/><path d='m21 7-5 5 5 5V7'/><path d='M12 20v-2M12 14v-2M12 8V6'/>"},
        {"lock", "<rect x='3' y='11' width='18' height='11' rx='2'/><path d='M7 11V7a5 5 0 0 1 10 0v4'/>"},
        {"unlock", "<rect x='3' y='11' width='18' height='11' rx='2'/><path d='M7 11V7a5 5 0 0 1 9.9-1'/>"},
        {"settings", "<circle cx='12' cy='12' r='3'/><path d='M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z'/>"},
        {"search", "<circle cx='11' cy='11' r='8'/><path d='m21 21-4.3-4.3'/>"},
        {"check", "<path d='M20 6 9 17l-5-5'/>"},
        {"x", "<path d='M18 6 6 18'/><path d='m6 6 12 12'/>"},
        {"plus", "<path d='M5 12h14'/><path d='M12 5v14'/>"},
        {"minus", "<path d='M5 12h14'/>"},
        {"chevron-right", "<path d='m9 18 6-6-6-6'/>"},
        {"chevron-down", "<path d='m6 9 6 6 6-6'/>"},
        {"arrow-up", "<path d='m5 12 7-7 7 7'/><path d='M12 19V5'/>"},
        {"arrow-down", "<path d='M12 5v14'/><path d='m19 12-7 7-7-7'/>"},
        {"arrow-up-right", "<path d='M7 7h10v10'/><path d='M7 17 17 7'/>"},
        {"copy", "<rect x='9' y='9' width='13' height='13' rx='2'/><path d='M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1'/>"},
        {"external-link", "<path d='M15 3h6v6'/><path d='M10 14 21 3'/><path d='M18 13v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h6'/>"},
        {"pin", "<path d='M12 17v5'/><path d='M9 10.76a2 2 0 0 1-1.11 1.79l-1.78.9A2 2 0 0 0 5 15.24V16a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-.76a2 2 0 0 0-1.11-1.79l-1.78-.9A2 2 0 0 1 15 10.76V7a1 1 0 0 1 1-1 2 2 0 0 0 0-4H8a2 2 0 0 0 0 4 1 1 0 0 1 1 1z'/>"},
        {"pin-off", "<path d='M12 17v5'/><path d='M15 9.34V7a1 1 0 0 1 1-1 2 2 0 0 0 0-4H7.89'/><path d='m2 2 20 20'/><path d='M9 9v1.76a2 2 0 0 1-1.11 1.79l-1.78.9A2 2 0 0 0 5 15.24V16a1 1 0 0 0 1 1h11'/>"},
        {"undo", "<path d='M3 7v6h6'/><path d='M21 17a9 9 0 0 0-9-9 9 9 0 0 0-6 2.3L3 13'/>"},
        {"save", "<path d='M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z'/><path d='M17 21v-8H7v8'/><path d='M7 3v5h8'/>"},
        {"trash", "<path d='M3 6h18'/><path d='M19 6v14c0 1-1 2-2 2H7c-1 0-2-1-2-2V6'/><path d='M8 6V4c0-1 1-2 2-2h4c1 0 2 1 2 2v2'/>"},
        {"play", "<polygon points='6 3 20 12 6 21 6 3'/>"},
        {"pause", "<rect x='6' y='4' width='4' height='16' rx='1'/><rect x='14' y='4' width='4' height='16' rx='1'/>"},
        {"skip-back", "<polygon points='19 20 9 12 19 4 19 20'/><path d='M5 19V5'/>"},
        {"skip-forward", "<polygon points='5 4 15 12 5 20 5 4'/><path d='M19 5v14'/>"},
        {"volume", "<polygon points='11 5 6 9 2 9 2 15 6 15 11 19 11 5'/><path d='M15.54 8.46a5 5 0 0 1 0 7.07'/><path d='M19.07 4.93a10 10 0 0 1 0 14.14'/>"},
        {"volume-x", "<polygon points='11 5 6 9 2 9 2 15 6 15 11 19 11 5'/><path d='m22 9-6 6'/><path d='m16 9 6 6'/>"},
        {"repeat", "<path d='m17 2 4 4-4 4'/><path d='M3 11v-1a4 4 0 0 1 4-4h14'/><path d='m7 22-4-4 4-4'/><path d='M21 13v1a4 4 0 0 1-4 4H3'/>"},
        {"maximize", "<path d='M8 3H5a2 2 0 0 0-2 2v3m18 0V5a2 2 0 0 0-2-2h-3m0 18h3a2 2 0 0 0 2-2v-3M3 16v3a2 2 0 0 0 2 2h3'/>"},
        {"minimize", "<path d='M8 3v3a2 2 0 0 1-2 2H3m18 0h-3a2 2 0 0 1-2-2V3m0 18v-3a2 2 0 0 1 2-2h3M3 16h3a2 2 0 0 1 2 2v3'/>"},
        {"eye", "<path d='M2 12s3-7 10-7 10 7 10 7-3 7-10 7-10-7-10-7Z'/><circle cx='12' cy='12' r='3'/>"},
        {"sliders", "<path d='M21 4h-7M10 4H3M21 12h-9M8 12H3M21 20h-5M12 20H3M14 2v4M8 10v4M16 18v4'/>"},
        {"hard-drive", "<path d='M22 12H2'/><path d='M5.45 5.11 2 12v6a2 2 0 0 0 2 2h16a2 2 0 0 0 2-2v-6l-3.45-6.89A2 2 0 0 0 16.76 4H7.24a2 2 0 0 0-1.79 1.11z'/><path d='M6 16h.01M10 16h.01'/>"},
        {"keyboard", "<rect x='2' y='4' width='20' height='16' rx='2'/><path d='M6 8h.01M10 8h.01M14 8h.01M18 8h.01M8 12h.01M12 12h.01M16 12h.01M7 16h10'/>"},
        {"refresh", "<path d='M3 12a9 9 0 0 1 9-9 9.75 9.75 0 0 1 6.74 2.74L21 8'/><path d='M21 3v5h-5'/><path d='M21 12a9 9 0 0 1-9 9 9.75 9.75 0 0 1-6.74-2.74L3 16'/><path d='M8 16H3v5'/>"},
    };
    return paths;
}

} // namespace

IconImageProvider::IconImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image) {
    m_cache.setMaxCost(1024); // ~1 MB of rendered crisp icons
}

QImage IconImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    // Format: <name>/<px>/<rrggbb>
    const QStringList parts = id.split('/');
    if (parts.isEmpty())
        return {};
    const QString name = parts[0];
    int px = (parts.size() >= 2) ? parts[1].toInt() : 28;
    if (px <= 0)
        px = requestedSize.isValid() ? std::max(requestedSize.width(), requestedSize.height()) : 28;
    px = std::clamp(px, 12, 128);
    QString color = (parts.size() >= 3 && parts[2].size() == 6) ? parts[2].toLower() : QStringLiteral("e4e4e7");

    const QString key = QString("%1/%2/%3").arg(name).arg(px).arg(color);
    {
        QMutexLocker lock(&m_mutex);
        if (const QImage *hit = m_cache.object(key)) {
            if (size)
                *size = hit->size();
            return *hit;
        }
    }

    const QByteArray body = iconPaths().value(name);
    if (body.isEmpty())
        return {};

    QByteArray svg;
    svg.reserve(220 + body.size());
    svg += "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' width='24' height='24' "
           "fill='none' stroke='#";
    svg += color.toLatin1();
    svg += "' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>";
    svg += body;
    svg += "</svg>";

    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QSvgRenderer renderer(svg);
    QPainter painter(&img);
    painter.setRenderHint(QPainter::Antialiasing, true);
    renderer.render(&painter, QRectF(0, 0, px, px));
    painter.end();

    if (size)
        *size = img.size();
    const int costKb = std::max(1, static_cast<int>(img.sizeInBytes() / 1024));
    {
        QMutexLocker lock(&m_mutex);
        m_cache.insert(key, new QImage(img), costKb);
    }
    return img;
}
