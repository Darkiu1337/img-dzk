#include "mediaformats.h"

#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <webp/demux.h>

namespace MediaFormats {

const QSet<QString> &rawExtensions() {
    static const QSet<QString> exts{
        "dng", "cr2", "cr3", "nef", "arw", "raf", "orf", "rw2", "pef", "srw", "rwl",
    };
    return exts;
}

const QSet<QString> &imageExtensions() {
    static const QSet<QString> exts{
        "png", "jpg", "jpeg", "jpe", "jfif", "bmp", "tif", "tiff", "tga",
        "ico", "icns", "svg", "svgz", "ppm", "pgm", "pbm", "pnm", "xbm", "xpm",
        "webp", "gif", "apng", "avif", "heic", "heif", "hif", "jxl",
        "dng", "cr2", "cr3", "nef", "arw", "raf", "orf", "rw2", "pef", "srw", "rwl",
    };
    return exts;
}

const QSet<QString> &videoExtensions() {
    static const QSet<QString> exts{
        "mp4", "m4v", "mkv", "webm", "mov", "avi", "wmv", "flv", "ogv", "ogg",
        "ts", "m2ts", "mts", "3gp", "mpg", "mpeg", "vob", "rmvb",
    };
    return exts;
}

bool isRawExtension(const QString &suffix) {
    return rawExtensions().contains(suffix.toLower());
}

bool isImageExtension(const QString &suffix) {
    return imageExtensions().contains(suffix.toLower());
}

bool isVideoExtension(const QString &suffix) {
    return videoExtensions().contains(suffix.toLower());
}

bool isSupportedExtension(const QString &suffix) {
    const QString s = suffix.toLower();
    return imageExtensions().contains(s) || videoExtensions().contains(s);
}

bool isSupportedFile(const QString &path) {
    return isSupportedExtension(QFileInfo(path).suffix());
}

static bool isWebpAnimated(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray bytes = f.readAll();
    if (bytes.isEmpty())
        return false;
    WebPData data{reinterpret_cast<const uint8_t *>(bytes.constData()),
                  static_cast<size_t>(bytes.size())};
    WebPDemuxer *demux = WebPDemux(&data);
    if (!demux)
        return false;
    const uint32_t flags = WebPDemuxGetI(demux, WEBP_FF_FORMAT_FLAGS);
    const uint32_t frames = WebPDemuxGetI(demux, WEBP_FF_FRAME_COUNT);
    WebPDemuxDelete(demux);
    return (flags & ANIMATION_FLAG) != 0 && frames > 1;
}

MediaKind classifyFile(const QString &path) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (videoExtensions().contains(suffix))
        return MediaKind::Video;
    if (!imageExtensions().contains(suffix))
        return MediaKind::Unknown;
    if (suffix == "gif") {
        QImageReader reader(path);
        return reader.supportsAnimation() && reader.imageCount() > 1
                   ? MediaKind::AnimatedImage
                   : MediaKind::StaticImage;
    }
    if (suffix == "webp") {
        return isWebpAnimated(path) ? MediaKind::AnimatedImage : MediaKind::StaticImage;
    }
    if (suffix == "apng") {
        return MediaKind::AnimatedImage;
    }
    return MediaKind::StaticImage;
}

QString kindToString(MediaKind kind) {
    switch (kind) {
    case MediaKind::StaticImage: return "image";
    case MediaKind::AnimatedImage: return "animated";
    case MediaKind::Video: return "video";
    case MediaKind::Unknown: return "none";
    }
    return "none";
}

QString formatFileSize(qint64 bytes) {
    if (bytes < 0) return "0 B";
    if (bytes < 1024) return QString("%1 B").arg(bytes);
    const double kb = bytes / 1024.0;
    if (kb < 1024.0) return QString("%1 KB").arg(kb, 0, 'f', kb < 10.0 ? 1 : 0);
    const double mb = kb / 1024.0;
    if (mb < 1024.0) return QString("%1 MB").arg(mb, 0, 'f', mb < 10.0 ? 2 : 1);
    const double gb = mb / 1024.0;
    return QString("%1 GB").arg(gb, 0, 'f', 2);
}

QString formatDuration(double seconds) {
    if (seconds < 0 || !std::isfinite(seconds))
        return "0:00";
    const qint64 total = static_cast<qint64>(std::llround(seconds));
    const qint64 h = total / 3600;
    const qint64 m = (total % 3600) / 60;
    const qint64 s = total % 60;
    if (h > 0)
        return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}

QString formatAspectRatio(int width, int height) {
    if (width <= 0 || height <= 0)
        return "-";
    const int g = std::gcd(width, height);
    const int rw = width / g;
    const int rh = height / g;
    if (rw <= 32 && rh <= 32)
        return QString("%1:%2").arg(rw).arg(rh);
    return QString("%1:1").arg(static_cast<double>(width) / height, 0, 'f', 2);
}

int naturalCompare(const QString &a, const QString &b) {
    // Deterministic natural comparison independent of C-locale QCollator quirks.
    int i = 0;
    int j = 0;
    const int na = a.size();
    const int nb = b.size();
    while (i < na && j < nb) {
        if (a[i].isDigit() && b[j].isDigit()) {
            int zi = i;
            while (zi < na && a[zi] == QLatin1Char('0')) ++zi;
            int zj = j;
            while (zj < nb && b[zj] == QLatin1Char('0')) ++zj;

            int ei = zi;
            while (ei < na && a[ei].isDigit()) ++ei;
            int ej = zj;
            while (ej < nb && b[ej].isDigit()) ++ej;

            const int lenA = ei - zi;
            const int lenB = ej - zj;
            if (lenA != lenB)
                return lenA < lenB ? -1 : 1;
            for (int k = 0; k < lenA; ++k) {
                if (a[zi + k] != b[zj + k])
                    return a[zi + k] < b[zj + k] ? -1 : 1;
            }
            // Equal numeric value; prefer shorter leading-zero run first.
            const int totalA = ei - i;
            const int totalB = ej - j;
            if (totalA != totalB)
                return totalA < totalB ? -1 : 1;
            i = ei;
            j = ej;
        } else {
            const QChar ca = a[i].toLower();
            const QChar cb = b[j].toLower();
            if (ca != cb)
                return ca < cb ? -1 : 1;
            ++i;
            ++j;
        }
    }
    if (i == na && j == nb)
        return QString::compare(a, b, Qt::CaseSensitive);
    return i < na ? 1 : -1;
}

static int naturalCompareFolderPath(const QString &dirA, const QString &dirB) {
    const QStringList partsA = dirA.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    const QStringList partsB = dirB.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    const int n = std::min(partsA.size(), partsB.size());
    for (int i = 0; i < n; ++i) {
        const int c = naturalCompare(partsA[i], partsB[i]);
        if (c != 0)
            return c;
    }
    if (partsA.size() != partsB.size())
        return partsA.size() < partsB.size() ? -1 : 1;
    return 0;
}

void sortEntries(QList<MediaEntry> &entries, const QString &sortMode, bool ascending, bool groupByFolder) {
    auto cmp = [&](const MediaEntry &a, const MediaEntry &b) {
        if (groupByFolder && a.folderPath != b.folderPath) {
            const int folderCmp = naturalCompareFolderPath(a.folderPath, b.folderPath);
            if (folderCmp != 0) {
                return (sortMode == "name" && !ascending) ? (folderCmp > 0) : (folderCmp < 0);
            }
        }
        int res = 0;
        if (sortMode == "modified") {
            if (a.mtimeMs != b.mtimeMs) res = a.mtimeMs < b.mtimeMs ? -1 : 1;
        } else if (sortMode == "created") {
            if (a.ctimeMs != b.ctimeMs) res = a.ctimeMs < b.ctimeMs ? -1 : 1;
        } else if (sortMode == "size") {
            if (a.size != b.size) res = a.size < b.size ? -1 : 1;
        } else if (sortMode == "type") {
            res = QString::compare(a.suffix, b.suffix, Qt::CaseInsensitive);
        }
        if (res == 0)
            res = naturalCompare(a.fileName, b.fileName);
        if (res == 0)
            res = naturalCompare(a.path, b.path);
        return ascending ? (res < 0) : (res > 0);
    };
    std::sort(entries.begin(), entries.end(), cmp);
}

} // namespace MediaFormats
