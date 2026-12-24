#include "imageeditor.h"
#include "imagedecoder.h"

#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSaveFile>
#include <QTransform>
#include <algorithm>

ImageEditor::ImageEditor(QObject *parent) : QObject(parent) {}

bool ImageEditor::hasActiveEditsFor(const QString &path) const {
    return m_dirty && !m_working.isNull() && !path.isEmpty() && path == m_activePath;
}

void ImageEditor::setActiveFile(const QString &path) {
    if (m_activePath == path)
        return;
    m_activePath = path;
    m_working = QImage();
    m_undoStack.clear();
    m_redoStack.clear();
    m_dirty = false;
    m_lastError.clear();
    emit changed();
}

void ImageEditor::setSourceImage(const QString &path, const QImage &img) {
    if (path != m_activePath || m_dirty)
        return;
    m_working = img;
    emit changed();
}

bool ImageEditor::ensureLoaded() {
    if (!m_working.isNull())
        return true;
    if (m_activePath.isEmpty()) {
        m_lastError = "No active image";
        emit changed();
        return false;
    }
    DecodedImage dec = ImageDecoder::decode(m_activePath, true);
    if (dec.image.isNull()) {
        m_lastError = dec.error.isEmpty() ? "Failed to decode image for editing" : dec.error;
        emit changed();
        return false;
    }
    m_working = dec.image;
    return true;
}

void ImageEditor::pushUndo(const QImage &prev) {
    m_undoStack.append(prev);
    while (m_undoStack.size() > MaxUndoSteps)
        m_undoStack.removeFirst();
    m_redoStack.clear();
}

bool ImageEditor::crop(int x, int y, int width, int height) {
    if (!ensureLoaded())
        return false;
    const QRect bounds = m_working.rect();
    const QRect rect = QRect(x, y, width, height).intersected(bounds);
    if (rect.isEmpty() || rect.width() < 1 || rect.height() < 1) {
        m_lastError = "Crop region is empty";
        emit changed();
        return false;
    }
    if (rect == bounds)
        return false;
    pushUndo(m_working);
    m_working = m_working.copy(rect);
    m_dirty = true;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

QString ImageEditor::cropToCopy(int x, int y, int width, int height) {
    if (!ensureLoaded())
        return {};
    const QRect bounds = m_working.rect();
    const QRect rect = QRect(x, y, width, height).intersected(bounds);
    if (rect.isEmpty() || rect.width() < 1 || rect.height() < 1) {
        m_lastError = "Crop region is empty";
        emit changed();
        return {};
    }

    const QFileInfo info(m_activePath);
    const QString origSuffix = info.suffix().toLower();
    QString outSuffix = "png";
    QByteArray fmt = "PNG";
    int quality = -1;
    if (origSuffix == "jpg" || origSuffix == "jpeg" || origSuffix == "jpe" || origSuffix == "jfif") {
        outSuffix = origSuffix;
        fmt = "JPEG";
        quality = 95;
    } else if (origSuffix == "webp") {
        outSuffix = "webp";
        fmt = "WEBP";
        quality = 95;
    } else if (origSuffix == "bmp") {
        outSuffix = "bmp";
        fmt = "BMP";
    } else if (origSuffix == "tif" || origSuffix == "tiff") {
        outSuffix = origSuffix;
        fmt = "TIFF";
    }

    const QString dirPath = info.absolutePath();
    const QString baseName = info.completeBaseName();
    QString dest = QString("%1/%2_crop.%3").arg(dirPath, baseName, outSuffix);
    for (int n = 2; QFileInfo::exists(dest); ++n) {
        dest = QString("%1/%2_crop_%3.%4").arg(dirPath, baseName).arg(n).arg(outSuffix);
    }

    const QImage cropped = m_working.copy(rect);
    QSaveFile file(dest);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        m_lastError = file.errorString();
        emit changed();
        return {};
    }
    if (!cropped.save(&file, fmt.constData(), quality)) {
        file.cancelWriting();
        m_lastError = QString("Failed to encode %1").arg(QString::fromLatin1(fmt));
        emit changed();
        return {};
    }
    if (!file.commit()) {
        m_lastError = file.errorString();
        emit changed();
        return {};
    }

    m_lastError.clear();
    emit changed();
    return dest;
}

bool ImageEditor::rotateCW() {
    if (!ensureLoaded())
        return false;
    pushUndo(m_working);
    QTransform t;
    t.rotate(90);
    m_working = m_working.transformed(t, Qt::SmoothTransformation);
    m_dirty = true;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

bool ImageEditor::rotateCCW() {
    if (!ensureLoaded())
        return false;
    pushUndo(m_working);
    QTransform t;
    t.rotate(-90);
    m_working = m_working.transformed(t, Qt::SmoothTransformation);
    m_dirty = true;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

bool ImageEditor::flipHorizontal() {
    if (!ensureLoaded())
        return false;
    pushUndo(m_working);
    m_working = m_working.flipped(Qt::Horizontal);
    m_dirty = true;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

bool ImageEditor::flipVertical() {
    if (!ensureLoaded())
        return false;
    pushUndo(m_working);
    m_working = m_working.flipped(Qt::Vertical);
    m_dirty = true;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

bool ImageEditor::resize(int width, int height) {
    if (!ensureLoaded())
        return false;
    width = std::clamp(width, 1, 16384);
    height = std::clamp(height, 1, 16384);
    if (width == m_working.width() && height == m_working.height())
        return false;
    pushUndo(m_working);
    m_working = m_working.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_dirty = true;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

bool ImageEditor::undo() {
    if (m_undoStack.isEmpty())
        return false;
    m_redoStack.append(m_working);
    m_working = m_undoStack.takeLast();
    m_dirty = !m_undoStack.isEmpty();
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

bool ImageEditor::redo() {
    if (m_redoStack.isEmpty())
        return false;
    m_undoStack.append(m_working);
    m_working = m_redoStack.takeLast();
    m_dirty = true;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    return true;
}

void ImageEditor::discard() {
    if (!m_dirty && m_undoStack.isEmpty() && m_redoStack.isEmpty())
        return;
    m_working = QImage();
    m_undoStack.clear();
    m_redoStack.clear();
    m_dirty = false;
    ++m_revision;
    m_lastError.clear();
    emit changed();
}

bool ImageEditor::save(const QString &targetPath) {
    if (!ensureLoaded())
        return false;
    const QString dest = targetPath.isEmpty() ? m_activePath : targetPath;
    if (dest.isEmpty()) {
        m_lastError = "No destination path specified";
        emit changed();
        return false;
    }

    QString suffix = QFileInfo(dest).suffix().toLower();
    QByteArray fmt = "PNG";
    int quality = -1;
    if (suffix == "jpg" || suffix == "jpeg" || suffix == "jpe" || suffix == "jfif") {
        fmt = "JPEG";
        quality = 95;
    } else if (suffix == "webp") {
        fmt = "WEBP";
        quality = 95;
    } else if (suffix == "bmp") {
        fmt = "BMP";
    } else if (suffix == "tif" || suffix == "tiff") {
        fmt = "TIFF";
    } else if (suffix == "png") {
        fmt = "PNG";
    }

    QSaveFile file(dest);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        m_lastError = file.errorString();
        emit changed();
        return false;
    }
    if (!m_working.save(&file, fmt.constData(), quality)) {
        file.cancelWriting();
        m_lastError = QString("Failed to encode %1").arg(QString::fromLatin1(fmt));
        emit changed();
        return false;
    }
    if (!file.commit()) {
        m_lastError = file.errorString();
        emit changed();
        return false;
    }

    m_activePath = dest;
    m_undoStack.clear();
    m_redoStack.clear();
    m_dirty = false;
    ++m_revision;
    m_lastError.clear();
    emit changed();
    emit saved(dest);
    return true;
}

bool ImageEditor::copyToClipboard() {
    if (!ensureLoaded())
        return false;
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setImage(m_working);
        return true;
    }
    return false;
}
