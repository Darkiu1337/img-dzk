#pragma once

#include <QDBusMessage>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// Native Wayland file chooser using xdg-desktop-portal over D-Bus.
class PortalFilePicker : public QObject {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);

    void openFiles(const QString &title, bool multiple = true);
    void openFolder(const QString &title);
    void saveFile(const QString &title, const QString &currentName, const QString &currentFolder);

signals:
    void filesSelected(const QStringList &paths);
    void folderSelected(const QString &path);
    void savePathSelected(const QString &path);
    void error(const QString &message);

private slots:
    void onPortalResponse(uint response, const QVariantMap &results, const QDBusMessage &message);

private:
    enum class Mode { OpenFiles, OpenFolder, SaveFile };
    void callPortal(const QString &method, const QString &title, const QVariantMap &options, Mode mode);
    QString nextToken();

    int m_counter = 0;
    QHash<QString, Mode> m_pending;
};
