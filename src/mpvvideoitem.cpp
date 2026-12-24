#include "mpvvideoitem.h"

#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickWindow>
#include <QVariantMap>
#include <algorithm>
#include <clocale>

namespace {

void *getProcAddress(void *, const char *name) {
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    if (!ctx)
        return nullptr;
    return reinterpret_cast<void *>(ctx->getProcAddress(QByteArray(name)));
}

void onMpvWakeup(void *ctx) {
    auto *item = static_cast<MpvVideoItem *>(ctx);
    QMetaObject::invokeMethod(item, "handleMpvEvents", Qt::QueuedConnection);
}

void onMpvRenderUpdate(void *ctx) {
    auto *item = static_cast<MpvVideoItem *>(ctx);
    QMetaObject::invokeMethod(item, "doUpdate", Qt::QueuedConnection);
}

} // namespace

class MpvRenderer : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvRenderer(MpvVideoItem *item) : m_item(item) {}

    ~MpvRenderer() override {
        if (m_item && m_item->renderContext()) {
            mpv_render_context_set_update_callback(m_item->renderContext(), nullptr, nullptr);
        }
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override {
        if (m_item && m_item->mpv() && !m_item->renderContext() && QOpenGLContext::currentContext()) {
            mpv_opengl_init_params glInit{getProcAddress, nullptr};
            mpv_render_param params[]{
                {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
                {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit},
                {MPV_RENDER_PARAM_INVALID, nullptr},
            };
            mpv_render_context *ctx = nullptr;
            if (mpv_render_context_create(&ctx, m_item->mpv(), params) >= 0) {
                m_item->setRenderContext(ctx);
                mpv_render_context_set_update_callback(ctx, onMpvRenderUpdate, m_item);
                QMetaObject::invokeMethod(m_item, "onRenderContextReady", Qt::QueuedConnection);
            }
        }
        return QQuickFramebufferObject::Renderer::createFramebufferObject(size);
    }

    void render() override {
        if (!m_item)
            return;
        mpv_render_context *ctx = m_item->renderContext();
        QOpenGLFramebufferObject *fbo = framebufferObject();
        if (!ctx || !fbo)
            return;

        mpv_opengl_fbo mpfbo{
            static_cast<int>(fbo->handle()),
            fbo->width(),
            fbo->height(),
            0,
        };
        int flipY = 0;
        mpv_render_param params[]{
            {MPV_RENDER_PARAM_OPENGL_FBO, &mpfbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flipY},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        mpv_render_context_render(ctx, params);
    }

private:
    MpvVideoItem *m_item;
};

MpvVideoItem::MpvVideoItem(QQuickItem *parent) : QQuickFramebufferObject(parent) {
    ensureMpv();
}

MpvVideoItem::~MpvVideoItem() {
    releaseRenderContext();
    if (m_mpv) {
        mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }
}

void MpvVideoItem::releaseRenderContext() {
    if (m_renderContext) {
        mpv_render_context_set_update_callback(m_renderContext, nullptr, nullptr);
        mpv_render_context_free(m_renderContext);
        m_renderContext = nullptr;
    }
}

void MpvVideoItem::ensureMpv() {
    if (m_mpv)
        return;

    std::setlocale(LC_NUMERIC, "C");
    m_mpv = mpv_create();
    if (!m_mpv) {
        m_errorString = "Failed to initialize libmpv";
        emit errorChanged();
        return;
    }

    mpv_set_option_string(m_mpv, "terminal", "no");
    mpv_set_option_string(m_mpv, "vo", "libmpv");
    mpv_set_option_string(m_mpv, "hwdec", m_hwdec.toUtf8().constData());
    mpv_set_option_string(m_mpv, "keep-open", "yes");
    mpv_set_option_string(m_mpv, "audio-display", "no");
    mpv_set_option_string(m_mpv, "loop-file", m_loop ? "inf" : "no");
    mpv_set_option_string(m_mpv, "volume-max", "130");
    mpv_set_property(m_mpv, "volume", MPV_FORMAT_DOUBLE, &m_volume);

    if (mpv_initialize(m_mpv) < 0) {
        m_errorString = "libmpv failed to start";
        mpv_destroy(m_mpv);
        m_mpv = nullptr;
        emit errorChanged();
        return;
    }

    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "width", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "height", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "track-list/count", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "aid", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "sid", MPV_FORMAT_INT64);

    mpv_set_wakeup_callback(m_mpv, onMpvWakeup, this);
}

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const {
    return new MpvRenderer(const_cast<MpvVideoItem *>(this));
}

void MpvVideoItem::doUpdate() {
    update();
}

void MpvVideoItem::onRenderContextReady() {
    m_renderReady = true;
    if (!m_pendingPath.isEmpty()) {
        const QString path = m_pendingPath;
        m_pendingPath.clear();
        dispatchLoadFile(path, m_pendingAutoPlay);
    }
}

void MpvVideoItem::dispatchLoadFile(const QString &path, bool autoPlay) {
    if (!m_mpv || path.isEmpty())
        return;
    ++m_pendingLoads;
    const QByteArray p = path.toUtf8();
    const char *cmd[] = {"loadfile", p.constData(), "replace", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
    setPaused(!autoPlay);
}

void MpvVideoItem::loadFile(const QString &path, bool autoPlay) {
    ensureMpv();
    if (!m_mpv)
        return;
    if (!path.isEmpty() && path == m_source)
        return;

    if (!m_errorString.isEmpty()) {
        m_errorString.clear();
        emit errorChanged();
    }

    m_source = path;
    m_position = 0.0;
    m_duration = 0.0;
    emit sourceChanged();
    emit positionChanged();
    emit durationChanged();

    if (!m_renderReady) {
        m_pendingPath = path;
        m_pendingAutoPlay = autoPlay;
        update();
        return;
    }

    dispatchLoadFile(path, autoPlay);
}

void MpvVideoItem::unload() {
    m_pendingPath.clear();
    m_activeEntryId = 0;
    m_pendingLoads = 0;
    if (!m_errorString.isEmpty()) {
        m_errorString.clear();
        emit errorChanged();
    }
    if (!m_mpv)
        return;
    const char *cmd[] = {"stop", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
    if (!m_source.isEmpty()) {
        m_source.clear();
        m_paused = true;
        m_position = 0.0;
        m_duration = 0.0;
        m_audioTracks.clear();
        m_subtitleTracks.clear();
        emit sourceChanged();
        emit pausedChanged();
        emit positionChanged();
        emit durationChanged();
        emit tracksChanged();
    }
}

void MpvVideoItem::togglePause() {
    setPaused(!m_paused);
}

void MpvVideoItem::setPaused(bool paused) {
    if (!m_mpv)
        return;
    int flag = paused ? 1 : 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
    if (m_paused != paused) {
        m_paused = paused;
        emit pausedChanged();
    }
}

void MpvVideoItem::seekRelative(double seconds) {
    if (!m_mpv || m_source.isEmpty())
        return;
    const QByteArray val = QByteArray::number(seconds, 'f', 2);
    const char *cmd[] = {"seek", val.constData(), "relative", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvVideoItem::seekAbsolute(double seconds) {
    if (!m_mpv || m_source.isEmpty())
        return;
    seconds = std::max(0.0, seconds);
    const QByteArray val = QByteArray::number(seconds, 'f', 2);
    const char *cmd[] = {"seek", val.constData(), "absolute", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvVideoItem::adjustVolume(double delta) {
    setVolume(m_volume + delta);
}

void MpvVideoItem::setVolume(double volume) {
    volume = std::clamp(volume, 0.0, 130.0);
    if (m_mpv)
        mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &volume);
    if (!qFuzzyCompare(m_volume, volume)) {
        m_volume = volume;
        emit volumeChanged();
    }
}

void MpvVideoItem::setMuted(bool muted) {
    if (m_mpv) {
        int flag = muted ? 1 : 0;
        mpv_set_property_async(m_mpv, 0, "mute", MPV_FORMAT_FLAG, &flag);
    }
    if (m_muted != muted) {
        m_muted = muted;
        emit mutedChanged();
    }
}

void MpvVideoItem::toggleMute() {
    setMuted(!m_muted);
}

void MpvVideoItem::setLoop(bool loop) {
    if (m_mpv)
        mpv_set_property_string(m_mpv, "loop-file", loop ? "inf" : "no");
    if (m_loop != loop) {
        m_loop = loop;
        emit loopChanged();
    }
}

void MpvVideoItem::setSpeed(double speed) {
    speed = std::clamp(speed, 0.25, 4.0);
    if (m_mpv)
        mpv_set_property_async(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE, &speed);
    if (!qFuzzyCompare(m_speed, speed)) {
        m_speed = speed;
        emit speedChanged();
    }
}

void MpvVideoItem::setHwdec(const QString &hwdec) {
    if (hwdec.isEmpty() || m_hwdec == hwdec)
        return;
    m_hwdec = hwdec;
    if (m_mpv)
        mpv_set_property_string(m_mpv, "hwdec", m_hwdec.toUtf8().constData());
    emit hwdecChanged();
}

void MpvVideoItem::stepFrameForward() {
    if (!m_mpv || m_source.isEmpty())
        return;
    const char *cmd[] = {"frame-step", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvVideoItem::stepFrameBackward() {
    if (!m_mpv || m_source.isEmpty())
        return;
    const char *cmd[] = {"frame-back-step", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvVideoItem::setAudioTrack(int id) {
    if (!m_mpv)
        return;
    int64_t aid = id;
    mpv_set_property_async(m_mpv, 0, "aid", MPV_FORMAT_INT64, &aid);
}

void MpvVideoItem::setSubtitleTrack(int id) {
    if (!m_mpv)
        return;
    if (id <= 0) {
        mpv_set_property_string(m_mpv, "sid", "no");
    } else {
        int64_t sid = id;
        mpv_set_property_async(m_mpv, 0, "sid", MPV_FORMAT_INT64, &sid);
    }
}

void MpvVideoItem::refreshTracks() {
    if (!m_mpv)
        return;
    QVariantList audio;
    QVariantList subs;
    int64_t count = 0;
    if (mpv_get_property(m_mpv, "track-list/count", MPV_FORMAT_INT64, &count) < 0)
        return;

    for (int64_t i = 0; i < count; ++i) {
        auto getProp = [&](const char *field) -> QString {
            const QByteArray name = QByteArray("track-list/") + QByteArray::number(i) + "/" + field;
            char *val = mpv_get_property_string(m_mpv, name.constData());
            QString out = val ? QString::fromUtf8(val) : QString();
            if (val) mpv_free(val);
            return out;
        };
        const QString type = getProp("type");
        const int id = getProp("id").toInt();
        const QString lang = getProp("lang");
        const QString title = getProp("title");
        const QString codec = getProp("codec");
        QString label = !title.isEmpty() ? title : (!lang.isEmpty() ? lang : QString("Track %1").arg(id));
        if (!codec.isEmpty())
            label += QString(" (%1)").arg(codec.toUpper());

        QVariantMap m;
        m.insert("id", id);
        m.insert("label", label);
        m.insert("lang", lang);
        if (type == "audio")
            audio.append(m);
        else if (type == "sub")
            subs.append(m);
    }

    m_audioTracks = std::move(audio);
    m_subtitleTracks = std::move(subs);
    emit tracksChanged();
}

void MpvVideoItem::handleMpvEvents() {
    while (m_mpv) {
        mpv_event *ev = mpv_wait_event(m_mpv, 0);
        if (!ev || ev->event_id == MPV_EVENT_NONE)
            break;

        if (ev->event_id == MPV_EVENT_PROPERTY_CHANGE) {
            auto *prop = static_cast<mpv_event_property *>(ev->data);
            if (!prop || !prop->name)
                continue;
            const QByteArray name(prop->name);
            if (name == "duration" && prop->format == MPV_FORMAT_DOUBLE) {
                m_duration = *static_cast<double *>(prop->data);
                emit durationChanged();
            } else if (name == "time-pos" && prop->format == MPV_FORMAT_DOUBLE) {
                m_position = *static_cast<double *>(prop->data);
                emit positionChanged();
            } else if (name == "pause" && prop->format == MPV_FORMAT_FLAG) {
                m_paused = (*static_cast<int *>(prop->data)) != 0;
                emit pausedChanged();
            } else if (name == "volume" && prop->format == MPV_FORMAT_DOUBLE) {
                m_volume = *static_cast<double *>(prop->data);
                emit volumeChanged();
            } else if (name == "mute" && prop->format == MPV_FORMAT_FLAG) {
                m_muted = (*static_cast<int *>(prop->data)) != 0;
                emit mutedChanged();
            } else if (name == "speed" && prop->format == MPV_FORMAT_DOUBLE) {
                m_speed = *static_cast<double *>(prop->data);
                emit speedChanged();
            } else if (name == "width" && prop->format == MPV_FORMAT_INT64) {
                m_videoWidth = static_cast<int>(*static_cast<int64_t *>(prop->data));
                emit videoSizeChanged();
            } else if (name == "height" && prop->format == MPV_FORMAT_INT64) {
                m_videoHeight = static_cast<int>(*static_cast<int64_t *>(prop->data));
                emit videoSizeChanged();
            } else if (name == "track-list/count") {
                refreshTracks();
            } else if (name == "aid" && prop->format == MPV_FORMAT_INT64) {
                m_currentAudioTrack = static_cast<int>(*static_cast<int64_t *>(prop->data));
                emit tracksChanged();
            } else if (name == "sid") {
                m_currentSubtitleTrack = (prop->format == MPV_FORMAT_INT64)
                                             ? static_cast<int>(*static_cast<int64_t *>(prop->data))
                                             : -1;
                emit tracksChanged();
            }
        } else if (ev->event_id == MPV_EVENT_START_FILE) {
            auto *sf = static_cast<mpv_event_start_file *>(ev->data);
            m_pendingLoads = std::max(0, m_pendingLoads - 1);
            m_activeEntryId = sf ? sf->playlist_entry_id : 0;
            if (!m_errorString.isEmpty()) {
                m_errorString.clear();
                emit errorChanged();
            }
        } else if (ev->event_id == MPV_EVENT_FILE_LOADED) {
            if (!m_errorString.isEmpty()) {
                m_errorString.clear();
                emit errorChanged();
            }
            refreshTracks();
        } else if (ev->event_id == MPV_EVENT_END_FILE) {
            auto *ef = static_cast<mpv_event_end_file *>(ev->data);
            if (ef && ef->reason == MPV_END_FILE_REASON_ERROR
                && !m_source.isEmpty()
                && m_pendingLoads == 0
                && (m_activeEntryId == 0 || ef->playlist_entry_id == m_activeEntryId)) {
                m_errorString = QString::fromUtf8(mpv_error_string(ef->error));
                emit errorChanged();
            }
        }
    }
}
