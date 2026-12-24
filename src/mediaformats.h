#pragma once

#include <QDateTime>
#include <QList>
#include <QSet>
#include <QString>

enum class MediaKind {
    Unknown = 0,
    StaticImage = 1,
    AnimatedImage = 2,
    Video = 3,
};

struct MediaEntry {
    QString path;
    QString folderPath;
    QString fileName;
    QString suffix;
    QString thumbUrl;
    MediaKind kind = MediaKind::Unknown;
    qint64 size = 0;
    qint64 mtimeMs = 0;
    qint64 ctimeMs = 0;
};

namespace MediaFormats {

const QSet<QString> &imageExtensions();
const QSet<QString> &videoExtensions();
const QSet<QString> &rawExtensions();

bool isSupportedExtension(const QString &suffix);
bool isImageExtension(const QString &suffix);
bool isVideoExtension(const QString &suffix);
bool isRawExtension(const QString &suffix);
bool isSupportedFile(const QString &path);

MediaKind classifyFile(const QString &path);
QString kindToString(MediaKind kind);

QString formatFileSize(qint64 bytes);
QString formatDuration(double seconds);
QString formatAspectRatio(int width, int height);

void sortEntries(QList<MediaEntry> &entries, const QString &sortMode, bool ascending, bool groupByFolder = false);
int naturalCompare(const QString &a, const QString &b);

} // namespace MediaFormats
