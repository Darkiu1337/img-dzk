#include "singleinstance.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QStandardPaths>
#include <unistd.h>

SingleInstance::SingleInstance(const QString &socketName, QObject *parent)
    : QObject(parent), m_socketPath(socketPath(socketName)) {}

SingleInstance::~SingleInstance() {
    if (m_server.isListening()) {
        m_server.close();
        QLocalServer::removeServer(m_socketPath);
    }
}

QString SingleInstance::socketPath(const QString &socketName) {
    const QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (!runtimeDir.isEmpty())
        return runtimeDir + "/" + socketName;
    return QString("/tmp/img-dzk-%1-%2").arg(getuid()).arg(socketName);
}

bool SingleInstance::trySendToPrimary(const QStringList &paths) {
    QLocalSocket socket;
    socket.connectToServer(m_socketPath);
    if (!socket.waitForConnected(250))
        return false;

    QJsonArray arr;
    for (const QString &p : paths)
        arr.append(p);
    QByteArray payload = QJsonDocument(arr).toJson(QJsonDocument::Compact);
    payload.append('\n');
    socket.write(payload);
    socket.flush();
    if (!socket.waitForBytesWritten(500))
        return false;
    socket.waitForReadyRead(500);
    const QByteArray reply = socket.readAll();
    socket.disconnectFromServer();
    return reply.startsWith("OK");
}

bool SingleInstance::startServer() {
    QLocalServer::removeServer(m_socketPath);
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *client = m_server.nextPendingConnection()) {
            connect(client, &QLocalSocket::readyRead, this, [this, client] {
                if (!client->canReadLine())
                    return;
                const QByteArray line = client->readLine().trimmed();
                QStringList paths;
                const QJsonDocument doc = QJsonDocument::fromJson(line);
                if (doc.isArray()) {
                    for (const auto &v : doc.array()) {
                        if (v.isString())
                            paths.append(v.toString());
                    }
                }
                client->write("OK\n");
                client->flush();
                client->disconnectFromServer();
                emit pathsReceived(paths);
            });
            connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        }
    });
    return m_server.listen(m_socketPath);
}
