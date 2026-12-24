#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>

// Asynchronous rich metadata + RGB/luminance histogram extractor using
// exiv2 (EXIF/IPTC/XMP), custom PNG chunk parser (tEXt/iTXt/zTXt), and libavformat (streams).
class MetadataExtractor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QVariantMap overview READ overview NOTIFY changed)
    Q_PROPERTY(QVariantMap cameraSummary READ cameraSummary NOTIFY changed)
    Q_PROPERTY(QVariantList exifEntries READ exifEntries NOTIFY changed)
    Q_PROPERTY(QVariantList tagEntries READ tagEntries NOTIFY changed)
    Q_PROPERTY(QVariantList textChunks READ textChunks NOTIFY changed)
    Q_PROPERTY(QVariantMap mediaSummary READ mediaSummary NOTIFY changed)
    Q_PROPERTY(QVariantList streams READ streams NOTIFY changed)
    Q_PROPERTY(QVariantList histR READ histR NOTIFY changed)
    Q_PROPERTY(QVariantList histG READ histG NOTIFY changed)
    Q_PROPERTY(QVariantList histB READ histB NOTIFY changed)
    Q_PROPERTY(QVariantList histL READ histL NOTIFY changed)
    Q_PROPERTY(bool hasHistogram READ hasHistogram NOTIFY changed)

public:
    explicit MetadataExtractor(QObject *parent = nullptr);

    bool loading() const { return m_loading; }
    QVariantMap overview() const { return m_overview; }
    QVariantMap cameraSummary() const { return m_cameraSummary; }
    QVariantList exifEntries() const { return m_exifEntries; }
    QVariantList tagEntries() const { return m_tagEntries; }
    QVariantList textChunks() const { return m_textChunks; }
    QVariantMap mediaSummary() const { return m_mediaSummary; }
    QVariantList streams() const { return m_streams; }
    QVariantList histR() const { return m_histR; }
    QVariantList histG() const { return m_histG; }
    QVariantList histB() const { return m_histB; }
    QVariantList histL() const { return m_histL; }
    bool hasHistogram() const { return !m_histL.isEmpty(); }

    void inspect(const QString &path, const QImage &optionalImage = {}, bool includeHistogram = true);
    void clear();

    struct MetadataSnapshot {
        QVariantMap overview;
        QVariantMap cameraSummary;
        QVariantList exifEntries;
        QVariantList tagEntries;
        QVariantList textChunks;
        QVariantMap mediaSummary;
        QVariantList streams;
        QVariantList histR;
        QVariantList histG;
        QVariantList histB;
        QVariantList histL;
    };

    // Synchronous helper for unit tests and worker threads.
    static MetadataSnapshot extractSync(const QString &path, const QImage &imageForHistogram = {},
                                        bool includeHistogram = true);
    static QVariantList parsePngTextChunks(const QString &path);
    static void computeHistogram(const QImage &image, QVariantList &r, QVariantList &g,
                                 QVariantList &b, QVariantList &l);

signals:
    void changed();

private:
    std::atomic<quint64> m_generation{0};
    bool m_loading = false;
    QVariantMap m_overview;
    QVariantMap m_cameraSummary;
    QVariantList m_exifEntries;
    QVariantList m_tagEntries;
    QVariantList m_textChunks;
    QVariantMap m_mediaSummary;
    QVariantList m_streams;
    QVariantList m_histR;
    QVariantList m_histG;
    QVariantList m_histB;
    QVariantList m_histL;
};
