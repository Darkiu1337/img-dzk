#pragma once

#include <QImage>
#include <QList>
#include <QObject>
#include <QString>

// Non-destructive working buffer with undo/redo stack and atomic QSaveFile writes.
class ImageEditor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(int imageWidth READ imageWidth NOTIFY changed)
    Q_PROPERTY(int imageHeight READ imageHeight NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)

public:
    explicit ImageEditor(QObject *parent = nullptr);

    bool dirty() const { return m_dirty; }
    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }
    int revision() const { return m_revision; }
    int imageWidth() const { return m_working.width(); }
    int imageHeight() const { return m_working.height(); }
    QString lastError() const { return m_lastError; }
    QString activePath() const { return m_activePath; }

    bool hasActiveEditsFor(const QString &path) const;
    QImage workingImage() const { return m_working; }

    void setActiveFile(const QString &path);
    void setSourceImage(const QString &path, const QImage &img);

    Q_INVOKABLE bool crop(int x, int y, int width, int height);
    Q_INVOKABLE QString cropToCopy(int x, int y, int width, int height);
    Q_INVOKABLE bool rotateCW();
    Q_INVOKABLE bool rotateCCW();
    Q_INVOKABLE bool flipHorizontal();
    Q_INVOKABLE bool flipVertical();
    Q_INVOKABLE bool resize(int width, int height);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE void discard();
    Q_INVOKABLE bool save(const QString &targetPath = {});
    Q_INVOKABLE bool copyToClipboard();

signals:
    void changed();
    void saved(const QString &path);

private:
    bool ensureLoaded();
    void pushUndo(const QImage &prev);

    QString m_activePath;
    QImage m_working;
    QList<QImage> m_undoStack;
    QList<QImage> m_redoStack;
    bool m_dirty = false;
    int m_revision = 0;
    QString m_lastError;
    static constexpr int MaxUndoSteps = 20;
};
