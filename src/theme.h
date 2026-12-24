#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QHash>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>

// Follows the Omarchy theme live: its whole palette, whether it is light or
// dark, Hyprland's window rounding as radius, and precomputed Rune-style surfaces.
class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QColor canvasBackground READ canvasBackground NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor surfaceElevated READ surfaceElevated NOTIFY changed)
    Q_PROPERTY(QColor surfaceElevatedHover READ surfaceElevatedHover NOTIFY changed)
    Q_PROPERTY(QColor surfaceElevatedPressed READ surfaceElevatedPressed NOTIFY changed)
    Q_PROPERTY(QColor surfaceRecessed READ surfaceRecessed NOTIFY changed)
    Q_PROPERTY(QColor surfaceHover READ surfaceHover NOTIFY changed)
    Q_PROPERTY(QColor ghostPressed READ ghostPressed NOTIFY changed)
    Q_PROPERTY(QColor surfaceHighlight READ surfaceHighlight NOTIFY changed)
    Q_PROPERTY(QColor borderSubtle READ borderSubtle NOTIFY changed)
    Q_PROPERTY(QColor borderStrong READ borderStrong NOTIFY changed)
    Q_PROPERTY(QColor textSecondary READ textSecondary NOTIFY changed)
    Q_PROPERTY(QColor textMuted READ textMuted NOTIFY changed)
    Q_PROPERTY(QColor danger READ danger NOTIFY changed)
    Q_PROPERTY(QColor success READ success NOTIFY changed)
    Q_PROPERTY(QColor warning READ warning NOTIFY changed)
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY changed)
    Q_PROPERTY(bool light READ light NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(int controlRadius READ controlRadius NOTIFY changed)
    Q_PROPERTY(int panelRadius READ panelRadius NOTIFY changed)
    Q_PROPERTY(QString uiFont READ uiFont NOTIFY changed)
    Q_PROPERTY(QString monoFont READ monoFont NOTIFY changed)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY changed)
    Q_PROPERTY(QString systemFont READ systemFont NOTIFY changed)
    Q_PROPERTY(QStringList availableFonts READ availableFonts NOTIFY changed)

public:
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr,
                   const QString &hyprctl = {}, const QString &hyprlandEvents = {});
    ~Theme() override;

    QColor accent() const { return m_accent; }
    QColor accentForeground() const { return m_accentForeground; }
    QColor background() const { return m_background; }
    QColor foreground() const { return m_foreground; }
    QColor canvasBackground() const { return m_canvasBackground; }
    QColor surface() const { return m_surface; }
    QColor surfaceElevated() const { return m_surfaceElevated; }
    QColor surfaceElevatedHover() const { return m_surfaceElevatedHover; }
    QColor surfaceElevatedPressed() const { return m_surfaceElevatedPressed; }
    QColor surfaceRecessed() const { return m_surfaceRecessed; }
    QColor surfaceHover() const { return m_surfaceHover; }
    QColor ghostPressed() const { return m_ghostPressed; }
    QColor surfaceHighlight() const { return m_surfaceHighlight; }
    QColor borderSubtle() const { return m_borderSubtle; }
    QColor borderStrong() const { return m_borderStrong; }
    QColor textSecondary() const { return m_textSecondary; }
    QColor textMuted() const { return m_textMuted; }
    QColor danger() const { return m_danger; }
    QColor success() const { return m_success; }
    QColor warning() const { return m_warning; }
    QVariantMap colors() const;
    bool light() const { return m_light; }
    int radius() const { return m_radius; }
    int controlRadius() const;
    int panelRadius() const;
    QString uiFont() const { return m_uiFont; }
    QString monoFont() const { return m_monoFont; }
    QString fontFamily() const { return m_fontFamily; }
    void setFontFamily(const QString &family);
    QString systemFont() const { return m_systemFont; }
    QStringList availableFonts() const { return m_availableFonts; }

    struct Palette {
        QHash<QString, QColor> colors;
        bool light = false;
    };
    static Palette readThemeColors(const QString &path);

signals:
    void changed();

private:
    QColor color(const QString &key) const;
    void recomputeDerivedColors();
    bool refreshFonts();
    void reload();
    void refreshRounding();

    QString m_directory;
    QString m_initialAppFont;
    QString m_fontFamily;
    QString m_systemFont;
    QString m_uiFont;
    QString m_monoFont;
    QStringList m_availableFonts;
    QHash<QString, QColor> m_colors;
    bool m_light = false;

    // Precomputed derived colors for zero-overhead property reads during hovers & animations.
    QColor m_accent;
    QColor m_accentForeground;
    QColor m_background;
    QColor m_foreground;
    QColor m_canvasBackground;
    QColor m_surface;
    QColor m_surfaceElevated;
    QColor m_surfaceElevatedHover;
    QColor m_surfaceElevatedPressed;
    QColor m_surfaceRecessed;
    QColor m_surfaceHover;
    QColor m_ghostPressed;
    QColor m_surfaceHighlight;
    QColor m_borderSubtle;
    QColor m_borderStrong;
    QColor m_textSecondary;
    QColor m_textMuted;
    QColor m_danger;
    QColor m_success;
    QColor m_warning;

    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    bool m_roundingAgain = false;
    QProcess m_roundingProcess;
    QTimer m_roundingTimeout;
    QLocalSocket m_events;
    QTimer m_reconnect;
};
