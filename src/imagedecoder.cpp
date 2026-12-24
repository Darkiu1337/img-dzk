#include "imagedecoder.h"
#include "mediaformats.h"

#include <QColorSpace>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QSvgRenderer>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include <avif/avif.h>
#include <jxl/decode.h>
#include <jxl/decode_cxx.h>
#include <jxl/resizable_parallel_runner.h>
#include <jxl/resizable_parallel_runner_cxx.h>
#include <lcms2.h>
#include <libheif/heif.h>
#include <libraw/libraw.h>
#include <webp/decode.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}

namespace {

QString profileDescription(cmsHPROFILE profile) {
    if (!profile)
        return {};
    const cmsUInt32Number size = cmsGetProfileInfoASCII(profile, cmsInfoDescription, "en", "US", nullptr, 0);
    if (size == 0 || size > 4096)
        return {};
    QByteArray buf(static_cast<int>(size), '\0');
    cmsGetProfileInfoASCII(profile, cmsInfoDescription, "en", "US", buf.data(), size);
    return QString::fromLatin1(buf.constData()).trimmed();
}

DecodedImage decodeHeif(const QString &path, bool applyIcc) {
    DecodedImage result;
    result.format = QFileInfo(path).suffix().toUpper();
    if (result.format.isEmpty()) result.format = "HEIF";

    heif_context *ctx = heif_context_alloc();
    if (!ctx) {
        result.error = "Failed to allocate libheif context";
        return result;
    }
    struct Guard {
        heif_context *ctx = nullptr;
        heif_image_handle *handle = nullptr;
        heif_image *img = nullptr;
        ~Guard() {
            if (img) heif_image_release(img);
            if (handle) heif_image_handle_release(handle);
            if (ctx) heif_context_free(ctx);
        }
    } g{ctx};

    const QByteArray nativePath = QFile::encodeName(path);
    heif_error err = heif_context_read_from_file(ctx, nativePath.constData(), nullptr);
    if (err.code != heif_error_Ok) {
        result.error = QString::fromUtf8(err.message);
        return result;
    }
    err = heif_context_get_primary_image_handle(ctx, &g.handle);
    if (err.code != heif_error_Ok) {
        result.error = QString::fromUtf8(err.message);
        return result;
    }

    result.originalWidth = heif_image_handle_get_width(g.handle);
    result.originalHeight = heif_image_handle_get_height(g.handle);
    result.bitDepth = heif_image_handle_get_luma_bits_per_pixel(g.handle);

    QByteArray icc;
    const size_t iccSize = heif_image_handle_get_raw_color_profile_size(g.handle);
    if (iccSize > 0 && iccSize < 16 * 1024 * 1024) {
        icc.resize(static_cast<int>(iccSize));
        err = heif_image_handle_get_raw_color_profile(g.handle, icc.data());
        if (err.code != heif_error_Ok)
            icc.clear();
    }

    err = heif_decode_image(g.handle, &g.img, heif_colorspace_RGB, heif_chroma_interleaved_RGBA, nullptr);
    if (err.code != heif_error_Ok) {
        result.error = QString::fromUtf8(err.message);
        return result;
    }

    int stride = 0;
    const uint8_t *data = heif_image_get_plane_readonly(g.img, heif_channel_interleaved, &stride);
    const int w = heif_image_get_width(g.img, heif_channel_interleaved);
    const int h = heif_image_get_height(g.img, heif_channel_interleaved);
    if (!data || w <= 0 || h <= 0) {
        result.error = "Invalid decoded HEIF image buffer";
        return result;
    }

    QImage img(w, h, QImage::Format_RGBA8888);
    for (int y = 0; y < h; ++y) {
        std::memcpy(img.scanLine(y), data + y * stride, static_cast<size_t>(w) * 4);
    }

    if (!icc.isEmpty()) {
        if (applyIcc)
            img = ImageDecoder::applyIccProfile(img, icc, &result.colorSpaceName);
        else
            result.colorSpaceName = ImageDecoder::iccProfileDescription(icc);
    } else {
        result.colorSpaceName = "sRGB";
    }
    result.image = std::move(img);
    result.originalWidth = result.image.width();
    result.originalHeight = result.image.height();
    return result;
}

DecodedImage decodeAvif(const QString &path, bool applyIcc) {
    DecodedImage result;
    result.format = "AVIF";

    avifDecoder *decoder = avifDecoderCreate();
    if (!decoder) {
        result.error = "Failed to allocate libavif decoder";
        return result;
    }
    decoder->maxThreads = 4;
    struct Guard {
        avifDecoder *dec;
        ~Guard() { avifDecoderDestroy(dec); }
    } g{decoder};

    const QByteArray nativePath = QFile::encodeName(path);
    avifResult r = avifDecoderSetIOFile(decoder, nativePath.constData());
    if (r != AVIF_RESULT_OK) {
        result.error = QString::fromUtf8(avifResultToString(r));
        return result;
    }
    r = avifDecoderParse(decoder);
    if (r != AVIF_RESULT_OK) {
        result.error = QString::fromUtf8(avifResultToString(r));
        return result;
    }
    r = avifDecoderNextImage(decoder);
    if (r != AVIF_RESULT_OK) {
        result.error = QString::fromUtf8(avifResultToString(r));
        return result;
    }

    avifImage *avifImg = decoder->image;
    result.bitDepth = avifImg->depth;
    result.originalWidth = static_cast<int>(avifImg->width);
    result.originalHeight = static_cast<int>(avifImg->height);

    avifRGBImage rgb;
    avifRGBImageSetDefaults(&rgb, avifImg);
    rgb.depth = 8;
    rgb.format = AVIF_RGB_FORMAT_RGBA;
    rgb.maxThreads = 4;

    QImage img(result.originalWidth, result.originalHeight, QImage::Format_RGBA8888);
    rgb.pixels = img.bits();
    rgb.rowBytes = static_cast<uint32_t>(img.bytesPerLine());

    r = avifImageYUVToRGB(avifImg, &rgb);
    if (r != AVIF_RESULT_OK) {
        result.error = QString::fromUtf8(avifResultToString(r));
        return result;
    }

    if (avifImg->icc.data && avifImg->icc.size > 0) {
        const QByteArray icc(reinterpret_cast<const char *>(avifImg->icc.data),
                             static_cast<int>(avifImg->icc.size));
        if (applyIcc)
            img = ImageDecoder::applyIccProfile(img, icc, &result.colorSpaceName);
        else
            result.colorSpaceName = ImageDecoder::iccProfileDescription(icc);
    } else {
        result.colorSpaceName = "sRGB";
    }
    result.image = std::move(img);
    return result;
}

DecodedImage decodeJxl(const QString &path, bool applyIcc) {
    DecodedImage result;
    result.format = "JXL";

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        result.error = f.errorString();
        return result;
    }
    const QByteArray data = f.readAll();
    if (data.isEmpty()) {
        result.error = "Empty JXL file";
        return result;
    }

    auto runner = JxlResizableParallelRunnerMake(nullptr);
    auto dec = JxlDecoderMake(nullptr);
    if (!dec || !runner) {
        result.error = "Failed to initialize libjxl decoder";
        return result;
    }

    if (JXL_DEC_SUCCESS != JxlDecoderSubscribeEvents(
            dec.get(), JXL_DEC_BASIC_INFO | JXL_DEC_COLOR_ENCODING | JXL_DEC_FULL_IMAGE)) {
        result.error = "JxlDecoderSubscribeEvents failed";
        return result;
    }
    if (JXL_DEC_SUCCESS != JxlDecoderSetParallelRunner(dec.get(), JxlResizableParallelRunner, runner.get())) {
        result.error = "JxlDecoderSetParallelRunner failed";
        return result;
    }

    JxlBasicInfo info{};
    JxlPixelFormat format{4, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0};
    QImage img;
    QByteArray icc;

    JxlDecoderSetInput(dec.get(), reinterpret_cast<const uint8_t *>(data.constData()),
                       static_cast<size_t>(data.size()));
    JxlDecoderCloseInput(dec.get());

    for (;;) {
        const JxlDecoderStatus status = JxlDecoderProcessInput(dec.get());
        if (status == JXL_DEC_ERROR) {
            result.error = "JPEG XL decode error";
            return result;
        }
        if (status == JXL_DEC_NEED_MORE_INPUT) {
            result.error = "Truncated JPEG XL file";
            return result;
        }
        if (status == JXL_DEC_BASIC_INFO) {
            if (JXL_DEC_SUCCESS != JxlDecoderGetBasicInfo(dec.get(), &info)) {
                result.error = "Failed to read JXL basic info";
                return result;
            }
            result.originalWidth = static_cast<int>(info.xsize);
            result.originalHeight = static_cast<int>(info.ysize);
            result.bitDepth = static_cast<int>(info.bits_per_sample);
            JxlResizableParallelRunnerSetThreads(
                runner.get(),
                JxlResizableParallelRunnerSuggestThreads(info.xsize, info.ysize));
        } else if (status == JXL_DEC_COLOR_ENCODING) {
            size_t iccSize = 0;
            if (JXL_DEC_SUCCESS == JxlDecoderGetICCProfileSize(dec.get(), JXL_COLOR_PROFILE_TARGET_DATA, &iccSize)
                && iccSize > 0 && iccSize < 16 * 1024 * 1024) {
                icc.resize(static_cast<int>(iccSize));
                if (JXL_DEC_SUCCESS != JxlDecoderGetColorAsICCProfile(
                        dec.get(), JXL_COLOR_PROFILE_TARGET_DATA,
                        reinterpret_cast<uint8_t *>(icc.data()), iccSize)) {
                    icc.clear();
                }
            }
        } else if (status == JXL_DEC_NEED_IMAGE_OUT_BUFFER) {
            size_t bufferSize = 0;
            if (JXL_DEC_SUCCESS != JxlDecoderImageOutBufferSize(dec.get(), &format, &bufferSize)) {
                result.error = "Failed to compute JXL output buffer size";
                return result;
            }
            img = QImage(static_cast<int>(info.xsize), static_cast<int>(info.ysize), QImage::Format_RGBA8888);
            const size_t imgBytes = static_cast<size_t>(img.sizeInBytes());
            if (img.isNull() || imgBytes < bufferSize) {
                result.error = "Failed to allocate JXL image buffer";
                return result;
            }
            if (JXL_DEC_SUCCESS != JxlDecoderSetImageOutBuffer(dec.get(), &format, img.bits(), imgBytes)) {
                result.error = "Failed to set JXL output buffer";
                return result;
            }
        } else if (status == JXL_DEC_FULL_IMAGE || status == JXL_DEC_SUCCESS) {
            break;
        }
    }

    if (img.isNull()) {
        result.error = "No image decoded from JXL";
        return result;
    }

    if (!icc.isEmpty()) {
        if (applyIcc)
            img = ImageDecoder::applyIccProfile(img, icc, &result.colorSpaceName);
        else
            result.colorSpaceName = ImageDecoder::iccProfileDescription(icc);
    } else {
        result.colorSpaceName = "sRGB";
    }
    result.image = std::move(img);
    return result;
}

DecodedImage decodeRaw(const QString &path, QSize targetSizeHint) {
    DecodedImage result;
    result.format = QFileInfo(path).suffix().toUpper();

    LibRaw raw;
    const QByteArray nativePath = QFile::encodeName(path);
    int ret = raw.open_file(nativePath.constData());
    if (ret != LIBRAW_SUCCESS) {
        result.error = QString::fromUtf8(libraw_strerror(ret));
        return result;
    }

    // For thumbnails, try the embedded preview first — orders of magnitude faster.
    if (!targetSizeHint.isEmpty() && targetSizeHint.width() <= 400 && targetSizeHint.height() <= 400) {
        if (raw.unpack_thumb() == LIBRAW_SUCCESS) {
            libraw_processed_image_t *thumb = raw.dcraw_make_mem_thumb(&ret);
            if (thumb) {
                QImage img;
                if (thumb->type == LIBRAW_IMAGE_JPEG) {
                    img.loadFromData(thumb->data, static_cast<int>(thumb->data_size), "JPEG");
                } else if (thumb->type == LIBRAW_IMAGE_BITMAP && thumb->colors == 3 && thumb->bits == 8) {
                    QImage tmp(thumb->data, thumb->width, thumb->height, thumb->width * 3, QImage::Format_RGB888);
                    img = tmp.copy();
                }
                LibRaw::dcraw_clear_mem(thumb);
                if (!img.isNull()) {
                    result.image = std::move(img);
                    result.originalWidth = raw.imgdata.sizes.width;
                    result.originalHeight = raw.imgdata.sizes.height;
                    result.colorSpaceName = "sRGB";
                    return result;
                }
            }
        }
    }

    raw.imgdata.params.use_camera_wb = 1;
    raw.imgdata.params.output_bps = 8;
    raw.imgdata.params.output_color = 1; // sRGB
    raw.imgdata.params.no_auto_bright = 0;

    ret = raw.unpack();
    if (ret != LIBRAW_SUCCESS) {
        result.error = QString::fromUtf8(libraw_strerror(ret));
        return result;
    }
    ret = raw.dcraw_process();
    if (ret != LIBRAW_SUCCESS) {
        result.error = QString::fromUtf8(libraw_strerror(ret));
        return result;
    }
    libraw_processed_image_t *mem = raw.dcraw_make_mem_image(&ret);
    if (!mem || ret != LIBRAW_SUCCESS) {
        if (mem) LibRaw::dcraw_clear_mem(mem);
        result.error = QString::fromUtf8(libraw_strerror(ret));
        return result;
    }

    QImage img;
    if (mem->type == LIBRAW_IMAGE_BITMAP && mem->colors == 3 && mem->bits == 8) {
        QImage tmp(mem->data, mem->width, mem->height, mem->width * 3, QImage::Format_RGB888);
        img = tmp.convertToFormat(QImage::Format_RGBA8888);
    }
    LibRaw::dcraw_clear_mem(mem);

    if (img.isNull()) {
        result.error = "Unsupported RAW pixel output";
        return result;
    }
    result.image = std::move(img);
    result.originalWidth = result.image.width();
    result.originalHeight = result.image.height();
    result.colorSpaceName = "sRGB";
    result.bitDepth = 8;
    return result;
}

DecodedImage decodeSvg(const QString &path, QSize targetSizeHint) {
    DecodedImage result;
    result.format = "SVG";
    QSvgRenderer renderer(path);
    if (!renderer.isValid()) {
        result.error = "Invalid SVG document";
        return result;
    }
    QSize defSize = renderer.defaultSize();
    if (defSize.isEmpty())
        defSize = QSize(1024, 1024);

    QSize renderSize = defSize;
    const int targetMax = targetSizeHint.isEmpty()
                              ? 1920
                              : std::max(targetSizeHint.width(), targetSizeHint.height());
    const int maxDim = std::max(defSize.width(), defSize.height());
    if (maxDim > 0 && maxDim < targetMax && targetSizeHint.isEmpty()) {
        renderSize = defSize.scaled(targetMax, targetMax, Qt::KeepAspectRatio);
    } else if (!targetSizeHint.isEmpty()) {
        renderSize = defSize.scaled(targetSizeHint, Qt::KeepAspectRatio);
    }
    renderSize.setWidth(std::max(1, renderSize.width()));
    renderSize.setHeight(std::max(1, renderSize.height()));

    QImage img(renderSize, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderer.render(&p);
    p.end();

    result.image = std::move(img);
    result.originalWidth = defSize.width();
    result.originalHeight = defSize.height();
    result.colorSpaceName = "sRGB";
    result.bitDepth = 8;
    return result;
}

DecodedImage decodeWebpFallback(const QString &path) {
    DecodedImage result;
    result.format = "WEBP";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        result.error = f.errorString();
        return result;
    }
    const QByteArray bytes = f.readAll();
    int w = 0, h = 0;
    uint8_t *rgba = WebPDecodeRGBA(reinterpret_cast<const uint8_t *>(bytes.constData()),
                                   static_cast<size_t>(bytes.size()), &w, &h);
    if (!rgba || w <= 0 || h <= 0) {
        if (rgba) WebPFree(rgba);
        result.error = "WebP decode failed";
        return result;
    }
    QImage img(w, h, QImage::Format_RGBA8888);
    for (int y = 0; y < h; ++y)
        std::memcpy(img.scanLine(y), rgba + static_cast<size_t>(y) * w * 4, static_cast<size_t>(w) * 4);
    WebPFree(rgba);
    result.image = std::move(img);
    result.originalWidth = w;
    result.originalHeight = h;
    result.colorSpaceName = "sRGB";
    return result;
}

DecodedImage decodeWithQt(const QString &path, bool applyIcc, QSize targetSizeHint) {
    DecodedImage result;
    QImageReader::setAllocationLimit(1024);

    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QByteArray fmt = reader.format();
    result.format = fmt.isEmpty() ? QFileInfo(path).suffix().toUpper() : QString::fromLatin1(fmt).toUpper();

    const QSize nativeSize = reader.size();
    if (!targetSizeHint.isEmpty() && !nativeSize.isEmpty()) {
        if (nativeSize.width() > targetSizeHint.width() || nativeSize.height() > targetSizeHint.height())
            reader.setScaledSize(nativeSize.scaled(targetSizeHint, Qt::KeepAspectRatio));
    }

    QImage img = reader.read();
    if (img.isNull()) {
        result.error = reader.errorString();
        return result;
    }

    result.originalWidth = nativeSize.isEmpty() ? img.width() : nativeSize.width();
    result.originalHeight = nativeSize.isEmpty() ? img.height() : nativeSize.height();
    result.bitDepth = img.depth() >= 24 ? 8 : std::max(1, img.depth());

    const QColorSpace cs = img.colorSpace();
    if (cs.isValid()) {
        result.colorSpaceName = cs.description().isEmpty() ? "Embedded ICC" : cs.description();
        if (applyIcc && cs != QColorSpace(QColorSpace::SRgb)) {
            const QByteArray icc = cs.iccProfile();
            if (!icc.isEmpty()) {
                img = ImageDecoder::applyIccProfile(img, icc, &result.colorSpaceName);
            } else {
                const QImage conv = img.convertedToColorSpace(QColorSpace::SRgb);
                if (!conv.isNull())
                    img = conv;
            }
        }
    } else {
        result.colorSpaceName = "sRGB";
    }

    result.image = std::move(img);
    return result;
}

} // namespace

namespace ImageDecoder {

QString iccProfileDescription(const QByteArray &iccBytes) {
    if (iccBytes.isEmpty())
        return "sRGB";
    cmsHPROFILE src = cmsOpenProfileFromMem(iccBytes.constData(), static_cast<cmsUInt32Number>(iccBytes.size()));
    if (!src)
        return "Embedded ICC";
    const QString desc = profileDescription(src);
    cmsCloseProfile(src);
    return desc.isEmpty() ? "Embedded ICC" : desc;
}

QImage applyIccProfile(const QImage &src, const QByteArray &iccBytes, QString *profileNameOut) {
    if (src.isNull() || iccBytes.isEmpty()) {
        if (profileNameOut) *profileNameOut = "sRGB";
        return src;
    }

    cmsHPROFILE inProfile = cmsOpenProfileFromMem(iccBytes.constData(),
                                                  static_cast<cmsUInt32Number>(iccBytes.size()));
    if (!inProfile) {
        if (profileNameOut) *profileNameOut = "Embedded ICC";
        return src;
    }
    if (profileNameOut) {
        const QString desc = profileDescription(inProfile);
        *profileNameOut = desc.isEmpty() ? "Embedded ICC" : desc;
    }

    if (cmsGetColorSpace(inProfile) != cmsSigRgbData) {
        cmsCloseProfile(inProfile);
        return src;
    }

    cmsHPROFILE srgb = cmsCreate_sRGBProfile();
    if (!srgb) {
        cmsCloseProfile(inProfile);
        return src;
    }

    QImage input = (src.format() == QImage::Format_RGBA8888)
                       ? src
                       : src.convertToFormat(QImage::Format_RGBA8888);
    QImage output(input.size(), QImage::Format_RGBA8888);

    cmsHTRANSFORM transform = cmsCreateTransform(
        inProfile, TYPE_RGBA_8, srgb, TYPE_RGBA_8, INTENT_PERCEPTUAL, cmsFLAGS_COPY_ALPHA);
    if (transform) {
        for (int y = 0; y < input.height(); ++y) {
            cmsDoTransform(transform, input.constScanLine(y), output.scanLine(y),
                           static_cast<cmsUInt32Number>(input.width()));
        }
        cmsDeleteTransform(transform);
        output.setColorSpace(QColorSpace::SRgb);
    } else {
        output = input;
    }

    cmsCloseProfile(inProfile);
    cmsCloseProfile(srgb);
    return output;
}

DecodedImage decode(const QString &path, bool applyIcc, QSize targetSizeHint) {
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        DecodedImage err;
        err.error = QString("File not found: %1").arg(path);
        return err;
    }

    const QString suffix = info.suffix().toLower();
    if (suffix == "heic" || suffix == "heif" || suffix == "hif")
        return decodeHeif(path, applyIcc);
    if (suffix == "avif")
        return decodeAvif(path, applyIcc);
    if (suffix == "jxl")
        return decodeJxl(path, applyIcc);
    if (MediaFormats::isRawExtension(suffix))
        return decodeRaw(path, targetSizeHint);
    if (suffix == "svg" || suffix == "svgz")
        return decodeSvg(path, targetSizeHint);

    DecodedImage res = decodeWithQt(path, applyIcc, targetSizeHint);
    if (res.image.isNull() && suffix == "webp")
        return decodeWebpFallback(path);
    return res;
}

VideoThumbResult decodeVideoThumbnail(const QString &path, QSize maxSize) {
    VideoThumbResult out;
    const QByteArray nativePath = QFile::encodeName(path);

    AVFormatContext *fmtCtx = nullptr;
    if (avformat_open_input(&fmtCtx, nativePath.constData(), nullptr, nullptr) < 0) {
        out.error = "Cannot open video stream";
        return out;
    }
    struct FmtGuard {
        AVFormatContext *ctx = nullptr;
        AVCodecContext *dec = nullptr;
        AVFrame *frame = nullptr;
        AVPacket *pkt = nullptr;
        SwsContext *sws = nullptr;
        ~FmtGuard() {
            if (sws) sws_freeContext(sws);
            if (pkt) av_packet_free(&pkt);
            if (frame) av_frame_free(&frame);
            if (dec) avcodec_free_context(&dec);
            if (ctx) avformat_close_input(&ctx);
        }
    } g{fmtCtx};

    if (avformat_find_stream_info(fmtCtx, nullptr) < 0) {
        out.error = "Cannot read video stream info";
        return out;
    }

    if (fmtCtx->duration != AV_NOPTS_VALUE && fmtCtx->duration > 0)
        out.durationSeconds = static_cast<double>(fmtCtx->duration) / AV_TIME_BASE;

    const AVCodec *codec = nullptr;
    const int videoStream = av_find_best_stream(fmtCtx, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (videoStream < 0 || !codec) {
        out.error = "No video track found";
        return out;
    }

    AVStream *st = fmtCtx->streams[videoStream];
    g.dec = avcodec_alloc_context3(codec);
    if (!g.dec || avcodec_parameters_to_context(g.dec, st->codecpar) < 0) {
        out.error = "Failed to initialize video decoder";
        return out;
    }
    g.dec->thread_count = 2;
    if (avcodec_open2(g.dec, codec, nullptr) < 0) {
        out.error = "Failed to open video codec";
        return out;
    }

    // Seek to ~10% of duration when possible to skip black intro frames.
    if (out.durationSeconds > 2.0 && st->time_base.num > 0) {
        const double targetSec = std::min(out.durationSeconds * 0.1, 15.0);
        const int64_t ts = static_cast<int64_t>(targetSec / av_q2d(st->time_base));
        av_seek_frame(fmtCtx, videoStream, ts, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(g.dec);
    }

    g.frame = av_frame_alloc();
    g.pkt = av_packet_alloc();
    bool gotFrame = false;

    for (int attempts = 0; attempts < 120 && av_read_frame(fmtCtx, g.pkt) >= 0; ++attempts) {
        if (g.pkt->stream_index != videoStream) {
            av_packet_unref(g.pkt);
            continue;
        }
        if (avcodec_send_packet(g.dec, g.pkt) >= 0) {
            if (avcodec_receive_frame(g.dec, g.frame) == 0) {
                gotFrame = true;
                av_packet_unref(g.pkt);
                break;
            }
        }
        av_packet_unref(g.pkt);
    }

    if (!gotFrame) {
        // Fallback: rewind to start and decode first frame.
        av_seek_frame(fmtCtx, videoStream, 0, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(g.dec);
        for (int attempts = 0; attempts < 60 && av_read_frame(fmtCtx, g.pkt) >= 0; ++attempts) {
            if (g.pkt->stream_index == videoStream && avcodec_send_packet(g.dec, g.pkt) >= 0
                && avcodec_receive_frame(g.dec, g.frame) == 0) {
                gotFrame = true;
                av_packet_unref(g.pkt);
                break;
            }
            av_packet_unref(g.pkt);
        }
    }

    if (!gotFrame || g.frame->width <= 0 || g.frame->height <= 0) {
        out.error = "Unable to decode video frame";
        return out;
    }

    const QSize dstSize = QSize(g.frame->width, g.frame->height).scaled(maxSize, Qt::KeepAspectRatio);
    const int dstW = std::max(1, dstSize.width());
    const int dstH = std::max(1, dstSize.height());

    g.sws = sws_getContext(
        g.frame->width, g.frame->height, static_cast<AVPixelFormat>(g.frame->format),
        dstW, dstH, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!g.sws) {
        out.error = "Failed to allocate scaler";
        return out;
    }

    QImage img(dstW, dstH, QImage::Format_RGBA8888);
    uint8_t *dstData[4] = {img.bits(), nullptr, nullptr, nullptr};
    int dstLinesize[4] = {static_cast<int>(img.bytesPerLine()), 0, 0, 0};
    sws_scale(g.sws, g.frame->data, g.frame->linesize, 0, g.frame->height, dstData, dstLinesize);

    out.image = std::move(img);
    return out;
}

} // namespace ImageDecoder
