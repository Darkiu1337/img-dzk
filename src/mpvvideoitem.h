#pragma once

#include <QQuickFramebufferObject>
#include <QString>
#include <QVariantList>
#include <mpv/client.h>
#include <mpv/render_gl.h>

class MpvRenderer;

// Lazy-initialized libmpv OpenGL video surface for QML.
// Keeps image launches instantaneous because mpv is only instantiated when the first video opens.
class MpvVideoItem : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(QString source READ source NOTIFY sourceChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY pausedChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(bool loop READ loop WRITE setLoop NOTIFY loopChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY videoSizeChanged)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY videoSizeChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int currentAudioTrack READ currentAudioTrack NOTIFY tracksChanged)
    Q_PROPERTY(int currentSubtitleTrack READ currentSubtitleTrack NOTIFY tracksChanged)
    Q_PROPERTY(QString hwdec READ hwdec WRITE setHwdec NOTIFY hwdecChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY sourceChanged)

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);
    ~MpvVideoItem() override;

    Renderer *createRenderer() const override;

    QString source() const { return m_source; }
    bool paused() const { return m_paused; }
    bool playing() const { return !m_source.isEmpty() && !m_paused; }
    double duration() const { return m_duration; }
    double position() const { return m_position; }
    double volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    bool loop() const { return m_loop; }
    double speed() const { return m_speed; }
    int videoWidth() const { return m_videoWidth; }
    int videoHeight() const { return m_videoHeight; }
    QVariantList audioTracks() const { return m_audioTracks; }
    QVariantList subtitleTracks() const { return m_subtitleTracks; }
    int currentAudioTrack() const { return m_currentAudioTrack; }
    int currentSubtitleTrack() const { return m_currentSubtitleTrack; }
    QString hwdec() const { return m_hwdec; }
    QString errorString() const { return m_errorString; }
    bool hasMedia() const { return !m_source.isEmpty(); }

    Q_INVOKABLE void loadFile(const QString &path, bool autoPlay = true);
    Q_INVOKABLE void unload();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void setPaused(bool paused);
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void seekAbsolute(double seconds);
    Q_INVOKABLE void adjustVolume(double delta);
    Q_INVOKABLE void setVolume(double volume);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void setLoop(bool loop);
    Q_INVOKABLE void setSpeed(double speed);
    Q_INVOKABLE void setHwdec(const QString &hwdec);
    Q_INVOKABLE void stepFrameForward();
    Q_INVOKABLE void stepFrameBackward();
    Q_INVOKABLE void setAudioTrack(int id);
    Q_INVOKABLE void setSubtitleTrack(int id);

    mpv_handle *mpv() const { return m_mpv; }
    mpv_render_context *renderContext() const { return m_renderContext; }
    void setRenderContext(mpv_render_context *ctx) { m_renderContext = ctx; }
    void releaseRenderContext();

signals:
    void sourceChanged();
    void pausedChanged();
    void durationChanged();
    void positionChanged();
    void volumeChanged();
    void mutedChanged();
    void loopChanged();
    void speedChanged();
    void videoSizeChanged();
    void tracksChanged();
    void hwdecChanged();
    void errorChanged();
    void onUpdate();

private slots:
    void handleMpvEvents();
    void doUpdate();
    void onRenderContextReady();

private:
    friend class MpvRenderer;
    void ensureMpv();
    void dispatchLoadFile(const QString &path, bool autoPlay);
    void refreshTracks();

    mpv_handle *m_mpv = nullptr;
    mpv_render_context *m_renderContext = nullptr;
    bool m_renderReady = false;
    QString m_pendingPath;
    bool m_pendingAutoPlay = true;
    int64_t m_activeEntryId = 0;
    int m_pendingLoads = 0;

    QString m_source;
    bool m_paused = true;
    double m_duration = 0.0;
    double m_position = 0.0;
    double m_volume = 100.0;
    bool m_muted = false;
    bool m_loop = true;
    double m_speed = 1.0;
    int m_videoWidth = 0;
    int m_videoHeight = 0;
    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    int m_currentAudioTrack = -1;
    int m_currentSubtitleTrack = -1;
    QString m_hwdec = "auto-safe";
    QString m_errorString;
};
