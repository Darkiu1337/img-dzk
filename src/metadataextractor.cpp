#include "metadataextractor.h"
#include "imagedecoder.h"
#include "mediaformats.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <QtConcurrent>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cmath>

#include <exiv2/exiv2.hpp>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/display.h>
#include <libavutil/pixdesc.h>
}

namespace {

QVariantMap makeKv(const QString &key, const QString &value, const QString &group = {}) {
    QVariantMap m;
    m.insert("key", key);
    m.insert("value", value);
    if (!group.isEmpty())
        m.insert("group", group);
    return m;
}

QString permissionsString(QFileDevice::Permissions p) {
    QString s;
    s += (p & QFileDevice::ReadOwner) ? 'r' : '-';
    s += (p & QFileDevice::WriteOwner) ? 'w' : '-';
    s += (p & QFileDevice::ExeOwner) ? 'x' : '-';
    s += (p & QFileDevice::ReadGroup) ? 'r' : '-';
    s += (p & QFileDevice::WriteGroup) ? 'w' : '-';
    s += (p & QFileDevice::ExeGroup) ? 'x' : '-';
    s += (p & QFileDevice::ReadOther) ? 'r' : '-';
    s += (p & QFileDevice::WriteOther) ? 'w' : '-';
    s += (p & QFileDevice::ExeOther) ? 'x' : '-';
    return s;
}

QByteArray zlibInflateRaw(const QByteArray &compressed) {
    // Qt's qUncompress expects a 4-byte big-endian uncompressed length header.
    // Try progressively larger size hints up to 8 MB.
    QByteArray wrapped(4 + compressed.size(), '\0');
    std::memcpy(wrapped.data() + 4, compressed.constData(), static_cast<size_t>(compressed.size()));
    for (quint32 hint : {65536u, 262144u, 1048576u, 4194304u, 8388608u}) {
        qToBigEndian(hint, wrapped.data());
        QByteArray out = qUncompress(wrapped);
        if (!out.isEmpty())
            return out;
    }
    return {};
}

QString formatRationalExposure(const Exiv2::ExifData &exif, const char *key) {
    auto it = exif.findKey(Exiv2::ExifKey(key));
    if (it == exif.end() || it->count() == 0)
        return {};
    const auto r = it->toRational();
    if (r.second == 0)
        return {};
    const double val = static_cast<double>(r.first) / static_cast<double>(r.second);
    if (val >= 1.0)
        return QString("%1 s").arg(val, 0, 'f', val == std::floor(val) ? 0 : 1);
    if (val > 0.0)
        return QString("1/%1 s").arg(qRound(1.0 / val));
    return {};
}

QString formatFNumber(const Exiv2::ExifData &exif, const char *key) {
    auto it = exif.findKey(Exiv2::ExifKey(key));
    if (it == exif.end() || it->count() == 0)
        return {};
    const auto r = it->toRational();
    if (r.second == 0)
        return {};
    const double val = static_cast<double>(r.first) / static_cast<double>(r.second);
    return QString("f/%1").arg(val, 0, 'f', std::fmod(val, 1.0) < 0.05 ? 0 : 1);
}

QString formatFocalLength(const Exiv2::ExifData &exif, const char *key) {
    auto it = exif.findKey(Exiv2::ExifKey(key));
    if (it == exif.end() || it->count() == 0)
        return {};
    const auto r = it->toRational();
    if (r.second == 0)
        return {};
    const double val = static_cast<double>(r.first) / static_cast<double>(r.second);
    return QString("%1 mm").arg(val, 0, 'f', std::fmod(val, 1.0) < 0.05 ? 0 : 1);
}

double gpsCoordToDecimal(const Exiv2::Exifdatum &datum, const QString &ref) {
    if (datum.count() < 3)
        return std::numeric_limits<double>::quiet_NaN();
    auto rat = [&](size_t i) -> double {
        const auto r = datum.toRational(i);
        return r.second == 0 ? 0.0 : static_cast<double>(r.first) / static_cast<double>(r.second);
    };
    double deg = rat(0) + rat(1) / 60.0 + rat(2) / 3600.0;
    if (ref == "S" || ref == "W")
        deg = -deg;
    return deg;
}

void extractMediaStreams(const QString &path, QVariantMap &mediaSummary, QVariantList &streams,
                         int &videoW, int &videoH) {
    const QByteArray nativePath = QFile::encodeName(path);
    AVFormatContext *fmtCtx = nullptr;
    if (avformat_open_input(&fmtCtx, nativePath.constData(), nullptr, nullptr) < 0)
        return;
    struct Guard {
        AVFormatContext *ctx;
        ~Guard() { avformat_close_input(&ctx); }
    } g{fmtCtx};

    if (avformat_find_stream_info(fmtCtx, nullptr) < 0)
        return;

    const double duration = fmtCtx->duration != AV_NOPTS_VALUE
                                ? static_cast<double>(fmtCtx->duration) / AV_TIME_BASE
                                : 0.0;
    mediaSummary.insert("container", fmtCtx->iformat && fmtCtx->iformat->long_name
                                         ? QString::fromUtf8(fmtCtx->iformat->long_name)
                                         : QString::fromUtf8(fmtCtx->iformat ? fmtCtx->iformat->name : "Unknown"));
    mediaSummary.insert("duration", MediaFormats::formatDuration(duration));
    mediaSummary.insert("durationSeconds", duration);
    if (fmtCtx->bit_rate > 0)
        mediaSummary.insert("bitrate", QString("%1 kb/s").arg(fmtCtx->bit_rate / 1000));
    mediaSummary.insert("streamCount", static_cast<int>(fmtCtx->nb_streams));

    for (unsigned i = 0; i < fmtCtx->nb_streams; ++i) {
        AVStream *st = fmtCtx->streams[i];
        AVCodecParameters *par = st->codecpar;
        QVariantMap sm;
        sm.insert("index", static_cast<int>(i));

        const AVCodec *codec = avcodec_find_decoder(par->codec_id);
        sm.insert("codec", codec ? QString::fromUtf8(codec->name).toUpper()
                                 : QString::fromUtf8(avcodec_get_name(par->codec_id)).toUpper());

        if (AVDictionaryEntry *lang = av_dict_get(st->metadata, "language", nullptr, 0))
            sm.insert("language", QString::fromUtf8(lang->value));
        if (AVDictionaryEntry *title = av_dict_get(st->metadata, "title", nullptr, 0))
            sm.insert("title", QString::fromUtf8(title->value));

        if (par->codec_type == AVMEDIA_TYPE_VIDEO) {
            sm.insert("type", "Video");
            sm.insert("resolution", QString("%1 × %2").arg(par->width).arg(par->height));
            if (videoW == 0 && par->width > 0) {
                videoW = par->width;
                videoH = par->height;
            }
            const AVRational fr = av_guess_frame_rate(fmtCtx, st, nullptr);
            if (fr.num > 0 && fr.den > 0)
                sm.insert("fps", QString("%1 fps").arg(av_q2d(fr), 0, 'f', 2));
            if (par->bit_rate > 0)
                sm.insert("bitrate", QString("%1 kb/s").arg(par->bit_rate / 1000));
            const char *pix = av_get_pix_fmt_name(static_cast<AVPixelFormat>(par->format));
            if (pix)
                sm.insert("pixelFormat", QString::fromLatin1(pix));
            if (par->color_primaries != AVCOL_PRI_UNSPECIFIED)
                sm.insert("colorPrimaries", QString::fromLatin1(av_color_primaries_name(par->color_primaries)));
            streams.append(sm);
        } else if (par->codec_type == AVMEDIA_TYPE_AUDIO) {
            sm.insert("type", "Audio");
            sm.insert("channels", QString("%1 ch").arg(par->ch_layout.nb_channels));
            if (par->sample_rate > 0)
                sm.insert("sampleRate", QString("%1 Hz").arg(par->sample_rate));
            if (par->bit_rate > 0)
                sm.insert("bitrate", QString("%1 kb/s").arg(par->bit_rate / 1000));
            streams.append(sm);
        } else if (par->codec_type == AVMEDIA_TYPE_SUBTITLE) {
            sm.insert("type", "Subtitle");
            streams.append(sm);
        }
    }
}

} // namespace

MetadataExtractor::MetadataExtractor(QObject *parent) : QObject(parent) {}

void MetadataExtractor::clear() {
    ++m_generation;
    m_loading = false;
    m_overview.clear();
    m_cameraSummary.clear();
    m_exifEntries.clear();
    m_tagEntries.clear();
    m_textChunks.clear();
    m_mediaSummary.clear();
    m_streams.clear();
    m_histR.clear();
    m_histG.clear();
    m_histB.clear();
    m_histL.clear();
    emit changed();
}

void MetadataExtractor::inspect(const QString &path, const QImage &optionalImage, bool includeHistogram) {
    if (path.isEmpty()) {
        clear();
        return;
    }
    const quint64 gen = ++m_generation;
    m_loading = true;
    emit changed();

    QPointer<MetadataExtractor> self(this);
    (void)QtConcurrent::run([self, gen, path, optionalImage, includeHistogram] {
        MetadataSnapshot snap = extractSync(path, optionalImage, includeHistogram);
        if (!self)
            return;
        QMetaObject::invokeMethod(
            self,
            [self, gen, snap = std::move(snap)]() mutable {
                if (!self || self->m_generation.load() != gen)
                    return;
                self->m_loading = false;
                self->m_overview = std::move(snap.overview);
                self->m_cameraSummary = std::move(snap.cameraSummary);
                self->m_exifEntries = std::move(snap.exifEntries);
                self->m_tagEntries = std::move(snap.tagEntries);
                self->m_textChunks = std::move(snap.textChunks);
                self->m_mediaSummary = std::move(snap.mediaSummary);
                self->m_streams = std::move(snap.streams);
                self->m_histR = std::move(snap.histR);
                self->m_histG = std::move(snap.histG);
                self->m_histB = std::move(snap.histB);
                self->m_histL = std::move(snap.histL);
                emit self->changed();
            },
            Qt::QueuedConnection);
    });
}

QVariantList MetadataExtractor::parsePngTextChunks(const QString &path) {
    QVariantList chunks;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return chunks;
    const QByteArray sig = f.read(8);
    static const QByteArray pngSig("\x89PNG\r\n\x1a\n", 8);
    if (sig != pngSig)
        return chunks;

    while (!f.atEnd()) {
        const QByteArray header = f.read(8);
        if (header.size() < 8)
            break;
        const quint32 len = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(header.constData()));
        const QByteArray type = header.mid(4, 4);
        if (type == "IEND" || type == "IDAT") {
            if (type == "IEND")
                break;
            if (!f.seek(f.pos() + len + 4))
                break;
            continue;
        }
        if (len > 16 * 1024 * 1024) {
            if (!f.seek(f.pos() + len + 4))
                break;
            continue;
        }
        const QByteArray data = f.read(len);
        f.read(4); // CRC

        if (type == "tEXt") {
            const int nul = data.indexOf('\0');
            if (nul > 0) {
                const QString key = QString::fromLatin1(data.left(nul));
                const QString val = QString::fromLatin1(data.mid(nul + 1));
                chunks.append(makeKv(key, val, "tEXt"));
            }
        } else if (type == "zTXt") {
            const int nul = data.indexOf('\0');
            if (nul > 0 && nul + 2 <= data.size()) {
                const QString key = QString::fromLatin1(data.left(nul));
                const QByteArray inflated = zlibInflateRaw(data.mid(nul + 2));
                if (!inflated.isEmpty())
                    chunks.append(makeKv(key, QString::fromUtf8(inflated), "zTXt"));
            }
        } else if (type == "iTXt") {
            const int nul1 = data.indexOf('\0');
            if (nul1 <= 0 || nul1 + 3 > data.size())
                continue;
            const QString key = QString::fromLatin1(data.left(nul1));
            const bool compressed = data[nul1 + 1] != 0;
            const int nul2 = data.indexOf('\0', nul1 + 3);
            if (nul2 < 0)
                continue;
            const int nul3 = data.indexOf('\0', nul2 + 1);
            if (nul3 < 0)
                continue;
            const QByteArray payload = data.mid(nul3 + 1);
            const QByteArray decoded = compressed ? zlibInflateRaw(payload) : payload;
            chunks.append(makeKv(key, QString::fromUtf8(decoded), "iTXt"));
        }
    }
    return chunks;
}

void MetadataExtractor::computeHistogram(const QImage &image, QVariantList &r, QVariantList &g,
                                         QVariantList &b, QVariantList &l) {
    r.clear();
    g.clear();
    b.clear();
    l.clear();
    if (image.isNull())
        return;

    QImage sample = (image.width() > 512 || image.height() > 512)
                        ? image.scaled(512, 512, Qt::KeepAspectRatio, Qt::FastTransformation)
                        : image;
    sample = sample.convertToFormat(QImage::Format_RGBA8888);

    std::array<quint32, 256> hr{}, hg{}, hb{}, hl{};
    for (int y = 0; y < sample.height(); ++y) {
        const uchar *line = sample.constScanLine(y);
        for (int x = 0; x < sample.width(); ++x) {
            const uchar rv = line[x * 4 + 0];
            const uchar gv = line[x * 4 + 1];
            const uchar bv = line[x * 4 + 2];
            const uchar lv = static_cast<uchar>(std::clamp(
                qRound(0.2126 * rv + 0.7152 * gv + 0.0722 * bv), 0, 255));
            ++hr[rv];
            ++hg[gv];
            ++hb[bv];
            ++hl[lv];
        }
    }

    quint32 maxVal = 1;
    // Ignore extreme 0 and 255 clipping spikes slightly if there's interior data.
    for (int i = 0; i < 256; ++i) {
        maxVal = std::max({maxVal, hr[i], hg[i], hb[i], hl[i]});
    }

    r.reserve(256);
    g.reserve(256);
    b.reserve(256);
    l.reserve(256);
    const double inv = 1.0 / static_cast<double>(maxVal);
    for (int i = 0; i < 256; ++i) {
        r.append(hr[i] * inv);
        g.append(hg[i] * inv);
        b.append(hb[i] * inv);
        l.append(hl[i] * inv);
    }
}

MetadataExtractor::MetadataSnapshot MetadataExtractor::extractSync(
    const QString &path, const QImage &imageForHistogram, bool includeHistogram) {
    MetadataSnapshot snap;
    const QFileInfo info(path);
    if (!info.exists())
        return snap;

    const MediaKind kind = MediaFormats::classifyFile(path);
    const QString suffix = info.suffix().toLower();

    snap.overview.insert("fileName", info.fileName());
    snap.overview.insert("fullPath", info.absoluteFilePath());
    snap.overview.insert("folder", info.absolutePath());
    snap.overview.insert("size", MediaFormats::formatFileSize(info.size()));
    snap.overview.insert("sizeBytes", info.size());
    snap.overview.insert("format", suffix.toUpper());
    snap.overview.insert("mediaKind", MediaFormats::kindToString(kind));
    snap.overview.insert("modified", QLocale().toString(info.lastModified(), QLocale::ShortFormat));
    const QDateTime birth = info.birthTime().isValid() ? info.birthTime() : info.metadataChangeTime();
    snap.overview.insert("created", QLocale().toString(birth, QLocale::ShortFormat));
    snap.overview.insert("permissions", permissionsString(info.permissions()));

    int w = imageForHistogram.isNull() ? 0 : imageForHistogram.width();
    int h = imageForHistogram.isNull() ? 0 : imageForHistogram.height();
    QString colorSpace = "sRGB";
    int bitDepth = 8;

    if (kind == MediaKind::Video) {
        extractMediaStreams(path, snap.mediaSummary, snap.streams, w, h);
    } else {
        if (suffix == "png" || suffix == "apng") {
            snap.textChunks = parsePngTextChunks(path);
        }
        if (w == 0 || h == 0) {
            QImageReader reader(path);
            reader.setAutoTransform(true);
            const QSize sz = reader.size();
            if (!sz.isEmpty()) {
                w = sz.width();
                h = sz.height();
            }
            if (!reader.format().isEmpty())
                snap.overview.insert("format", QString::fromLatin1(reader.format()).toUpper());
        }
        if (kind == MediaKind::AnimatedImage) {
            QImageReader reader(path);
            const int frames = reader.imageCount();
            snap.mediaSummary.insert("container", suffix.toUpper() + " Animation");
            if (frames > 0)
                snap.mediaSummary.insert("frames", frames);
        }

        // EXIF / IPTC / XMP via Exiv2
        try {
            const QByteArray nativePath = QFile::encodeName(path);
            Exiv2::Image::UniquePtr img = Exiv2::ImageFactory::open(nativePath.constData());
            if (img) {
                img->readMetadata();
                if (w == 0 && img->pixelWidth() > 0) {
                    w = static_cast<int>(img->pixelWidth());
                    h = static_cast<int>(img->pixelHeight());
                }
                if (img->iccProfileDefined()) {
                    const auto &icc = img->iccProfile();
                    if (icc.size() > 0) {
                        const QByteArray iccBytes(reinterpret_cast<const char *>(icc.c_data()),
                                                  static_cast<int>(icc.size()));
                        colorSpace = ImageDecoder::iccProfileDescription(iccBytes);
                    }
                }

                const Exiv2::ExifData &exif = img->exifData();
                auto getStr = [&](const char *key) -> QString {
                    auto it = exif.findKey(Exiv2::ExifKey(key));
                    return (it != exif.end()) ? QString::fromStdString(it->print(&exif)).trimmed() : QString();
                };

                const QString make = getStr("Exif.Image.Make");
                const QString model = getStr("Exif.Image.Model");
                const QString lens = getStr("Exif.Photo.LensModel");
                const QString aperture = formatFNumber(exif, "Exif.Photo.FNumber");
                const QString shutter = formatRationalExposure(exif, "Exif.Photo.ExposureTime");
                const QString iso = getStr("Exif.Photo.ISOSpeedRatings");
                const QString focal = formatFocalLength(exif, "Exif.Photo.FocalLength");
                const QString taken = getStr("Exif.Photo.DateTimeOriginal");
                const QString software = getStr("Exif.Image.Software");

                if (!make.isEmpty()) snap.cameraSummary.insert("make", make);
                if (!model.isEmpty()) snap.cameraSummary.insert("model", model);
                if (!lens.isEmpty()) snap.cameraSummary.insert("lens", lens);
                if (!aperture.isEmpty()) snap.cameraSummary.insert("aperture", aperture);
                if (!shutter.isEmpty()) snap.cameraSummary.insert("shutter", shutter);
                if (!iso.isEmpty()) snap.cameraSummary.insert("iso", iso);
                if (!focal.isEmpty()) snap.cameraSummary.insert("focalLength", focal);
                if (!taken.isEmpty()) snap.cameraSummary.insert("dateTaken", taken);
                if (!software.isEmpty()) snap.cameraSummary.insert("software", software);

                auto latIt = exif.findKey(Exiv2::ExifKey("Exif.GPSInfo.GPSLatitude"));
                auto lonIt = exif.findKey(Exiv2::ExifKey("Exif.GPSInfo.GPSLongitude"));
                if (latIt != exif.end() && lonIt != exif.end()) {
                    const double lat = gpsCoordToDecimal(*latIt, getStr("Exif.GPSInfo.GPSLatitudeRef"));
                    const double lon = gpsCoordToDecimal(*lonIt, getStr("Exif.GPSInfo.GPSLongitudeRef"));
                    if (std::isfinite(lat) && std::isfinite(lon)) {
                        snap.cameraSummary.insert("gps", QString("%1, %2").arg(lat, 0, 'f', 6).arg(lon, 0, 'f', 6));
                    }
                }

                for (const auto &datum : exif) {
                    const QString key = QString::fromStdString(datum.key());
                    QString val = QString::fromStdString(datum.print(&exif)).trimmed();
                    if (val.size() > 512)
                        val = val.left(512) + "…";
                    if (!val.isEmpty())
                        snap.exifEntries.append(makeKv(key, val, QString::fromStdString(datum.groupName())));
                }

                for (const auto &datum : img->iptcData()) {
                    const QString key = QString::fromStdString(datum.key());
                    QString val = QString::fromStdString(datum.toString()).trimmed();
                    if (val.size() > 1024)
                        val = val.left(1024) + "…";
                    if (!val.isEmpty())
                        snap.tagEntries.append(makeKv(key, val, "IPTC"));
                }

                for (const auto &datum : img->xmpData()) {
                    const QString key = QString::fromStdString(datum.key());
                    QString val = QString::fromStdString(datum.toString()).trimmed();
                    if (val.size() > 1024)
                        val = val.left(1024) + "…";
                    if (!val.isEmpty())
                        snap.tagEntries.append(makeKv(key, val, "XMP"));
                }
            }
        } catch (const Exiv2::Error &) {
            // Non-EXIF or unsupported container — silently keep filesystem metadata.
        }
    }

    if (w > 0 && h > 0) {
        snap.overview.insert("width", w);
        snap.overview.insert("height", h);
        snap.overview.insert("dimensions", QString("%1 × %2").arg(w).arg(h));
        snap.overview.insert("megapixels", QString("%1 MP").arg((double(w) * h) / 1e6, 0, 'f', 2));
        snap.overview.insert("aspectRatio", MediaFormats::formatAspectRatio(w, h));
    } else {
        snap.overview.insert("dimensions", "-");
        snap.overview.insert("aspectRatio", "-");
    }
    snap.overview.insert("colorSpace", colorSpace);
    snap.overview.insert("bitDepth", QString("%1-bit").arg(bitDepth));

    if (includeHistogram && kind != MediaKind::Video && !imageForHistogram.isNull()) {
        computeHistogram(imageForHistogram, snap.histR, snap.histG, snap.histB, snap.histL);
    }

    return snap;
}
