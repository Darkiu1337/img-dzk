#include "portalfilepicker.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QUrl>

namespace {

constexpr auto kPortalService = "org.freedesktop.portal.Desktop";
constexpr auto kPortalPath = "/org/freedesktop/portal/desktop";
constexpr auto kFileChooserIface = "org.freedesktop.portal.FileChooser";
constexpr auto kRequestIface = "org.freedesktop.portal.Request";

} // namespace

PortalFilePicker::PortalFilePicker(QObject *parent) : QObject(parent) {}

QString PortalFilePicker::nextToken() {
    return QString("img_dzk_%1_%2").arg(QCoreApplication::applicationPid()).arg(++m_counter);
}

void PortalFilePicker::openFiles(const QString &title, bool multiple) {
    QVariantMap opts;
    opts.insert("multiple", multiple);
    callPortal("OpenFile", title, opts, Mode::OpenFiles);
}

void PortalFilePicker::openFolder(const QString &title) {
    QVariantMap opts;
    opts.insert("directory", true);
    callPortal("OpenFile", title, opts, Mode::OpenFolder);
}

void PortalFilePicker::saveFile(const QString &title, const QString &currentName,
                                const QString &currentFolder) {
    QVariantMap opts;
    if (!currentName.isEmpty())
        opts.insert("current_name", currentName);
    if (!currentFolder.isEmpty())
        opts.insert("current_folder", QFile::encodeName(currentFolder + '\0'));
    callPortal("SaveFile", title, opts, Mode::SaveFile);
}

void PortalFilePicker::callPortal(const QString &method, const QString &title,
                                  const QVariantMap &options, Mode mode) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit error("Session D-Bus is unavailable");
        return;
    }

    const QString token = nextToken();
    QVariantMap opts = options;
    opts.insert("handle_token", token);

    QString sender = bus.baseService().mid(1);
    sender.replace('.', '_');
    const QString expectedPath =
        QString("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

    m_pending.insert(expectedPath, mode);
    bus.connect(kPortalService, expectedPath, kRequestIface, "Response",
                this, SLOT(onPortalResponse(uint,QVariantMap,QDBusMessage)));

    QDBusMessage call = QDBusMessage::createMethodCall(
        kPortalService, kPortalPath, kFileChooserIface, method);
    call << QString() << title << opts;

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, watcher, expectedPath, mode](QDBusPendingCallWatcher *) {
                QDBusPendingReply<QDBusObjectPath> reply = *watcher;
                watcher->deleteLater();
                if (reply.isError()) {
                    m_pending.remove(expectedPath);
                    QDBusConnection::sessionBus().disconnect(
                        kPortalService, expectedPath, kRequestIface, "Response",
                        this, SLOT(onPortalResponse(uint,QVariantMap,QDBusMessage)));
                    emit error(reply.error().message().isEmpty()
                                   ? "File picker portal failed"
                                   : reply.error().message());
                    return;
                }
                const QString actualPath = reply.value().path();
                if (!actualPath.isEmpty() && actualPath != expectedPath) {
                    m_pending.remove(expectedPath);
                    m_pending.insert(actualPath, mode);
                    auto bus2 = QDBusConnection::sessionBus();
                    bus2.disconnect(kPortalService, expectedPath, kRequestIface, "Response",
                                    this, SLOT(onPortalResponse(uint,QVariantMap,QDBusMessage)));
                    bus2.connect(kPortalService, actualPath, kRequestIface, "Response",
                                 this, SLOT(onPortalResponse(uint,QVariantMap,QDBusMessage)));
                }
            });
}

void PortalFilePicker::onPortalResponse(uint response, const QVariantMap &results,
                                        const QDBusMessage &message) {
    const QString reqPath = message.path();
    if (!m_pending.contains(reqPath))
        return;
    const Mode mode = m_pending.take(reqPath);
    QDBusConnection::sessionBus().disconnect(
        kPortalService, reqPath, kRequestIface, "Response",
        this, SLOT(onPortalResponse(uint,QVariantMap,QDBusMessage)));

    if (response != 0)
        return;

    const QStringList uris = results.value("uris").toStringList();
    QStringList paths;
    for (const QString &u : uris) {
        const QUrl url(u);
        if (url.isLocalFile())
            paths.append(url.toLocalFile());
    }
    if (paths.isEmpty())
        return;

    if (mode == Mode::OpenFiles)
        emit filesSelected(paths);
    else if (mode == Mode::OpenFolder)
        emit folderSelected(paths.first());
    else
        emit savePathSelected(paths.first());
}
