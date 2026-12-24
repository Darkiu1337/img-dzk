#pragma once

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

struct DecodedImage {
    QImage image;
    QString format;
    QString colorSpaceName;
    int bitDepth = 8;
    int originalWidth = 0;
    int originalHeight = 0;
    QString error;
};

struct VideoThumbResult {
    QImage image;
    double durationSeconds = 0.0;
    QString error;
};

namespace ImageDecoder {

DecodedImage decode(const QString &path, bool applyIcc = true, QSize targetSizeHint = {});
VideoThumbResult decodeVideoThumbnail(const QString &path, QSize maxSize = QSize(240, 180));
QImage applyIccProfile(const QImage &src, const QByteArray &iccBytes, QString *profileNameOut = nullptr);
QString iccProfileDescription(const QByteArray &iccBytes);

} // namespace ImageDecoder
