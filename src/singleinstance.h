#pragma once

#include <QLocalServer>
#include <QObject>
#include <QStringList>

// Lightweight single-instance IPC over a Unix domain socket in XDG_RUNTIME_DIR.
// Second invocations forward their paths to the running window and exit cleanly.
class SingleInstance : public QObject {
    Q_OBJECT

public:
    explicit SingleInstance(const QString &socketName = "img-dzk.sock", QObject *parent = nullptr);
    ~SingleInstance() override;

    static QString socketPath(const QString &socketName = "img-dzk.sock");
    bool trySendToPrimary(const QStringList &paths);
    bool startServer();

signals:
    void pathsReceived(const QStringList &paths);

private:
    QString m_socketPath;
    QLocalServer m_server;
};
