// Theme watching follows Omacut / Omarchy (MIT, David Heinemeier Hansson).
#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {

const QHash<QString, QColor> &fallbackColors() {
    static const QHash<QString, QColor> colors{
        {"accent", QColor("#FFD60A")},    {"background", QColor("#0e0e10")},
        {"foreground", QColor("#e6e6e9")}, {"selection", QColor("#2a2a30")},
        {"muted", QColor("#6e6e78")},     {"red", QColor("#f7768e")},
        {"green", QColor("#9ece6a")},     {"yellow", QColor("#e0af68")},
        {"orange", QColor("#ff9e64")},    {"blue", QColor("#7aa2f7")},
        {"magenta", QColor("#bb9af7")},   {"cyan", QColor("#7dcfff")},
    };
    return colors;
}

const QList<QStringList> &aliases() {
    static const QList<QStringList> aliases{
        {"background", "bg", "color0"}, {"foreground", "fg", "color7"},
        {"red", "color1"},              {"green", "color2"},
        {"yellow", "color3"},           {"blue", "color4"},
        {"magenta", "color5", "purple"}, {"cyan", "color6"},
        {"muted", "color8", "dark_foreground"},
        {"selection", "selection_background", "color8", "background"},
        {"orange", "yellow"},
    };
    return aliases;
}

double luminance(const QColor &c) {
    auto linear = [](double v) {
        return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
    };
    return .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
}

QColor blend(const QColor &a, const QColor &b, double t) {
    const double u = 1.0 - std::clamp(t, 0.0, 1.0);
    return QColor::fromRgbF(
        static_cast<float>(a.redF() * u + b.redF() * (1.0 - u)),
        static_cast<float>(a.greenF() * u + b.greenF() * (1.0 - u)),
        static_cast<float>(a.blueF() * u + b.blueF() * (1.0 - u)),
        static_cast<float>(a.alphaF() * u + b.alphaF() * (1.0 - u)));
}

QColor withAlpha(const QColor &c, double a) {
    QColor out = c;
    out.setAlphaF(static_cast<float>(std::clamp(a, 0.0, 1.0)));
    return out;
}

QString unescapeXml(QString s) {
    s.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return s;
}

QString matchInstalledFamily(const QString &candidate, const QStringList &installed) {
    const QString trimmed = candidate.trimmed();
    if (trimmed.isEmpty())
        return {};
    for (const QString &fam : installed) {
        if (fam.compare(trimmed, Qt::CaseInsensitive) == 0)
            return fam;
    }
    return {};
}

QString readFontconfigFamily() {
    QFile file(QDir::homePath() + QStringLiteral("/.config/fontconfig/fonts.conf"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    const QString xml = QString::fromUtf8(file.readAll());
    static const QRegularExpression re(
        R"re(<edit[^>]*name=["']family["'][^>]*>[\s\S]*?<string>([^<]+)</string>)re");
    const auto match = re.match(xml);
    if (!match.hasMatch())
        return {};
    return unescapeXml(match.captured(1).trimmed());
}

QString resolveSystemUiFont(const QStringList &installed, const QString &initialAppFont) {
    const QString fcFam = readFontconfigFamily();
    if (const QString matched = matchInstalledFamily(fcFam, installed); !matched.isEmpty())
        return matched;

    const QString gen = QFontDatabase::systemFont(QFontDatabase::GeneralFont).family().trimmed();
    if (!gen.isEmpty() && !gen.contains(','))
        return gen;

    if (!initialAppFont.isEmpty())
        return initialAppFont;
    return QStringLiteral("sans-serif");
}

QString resolveSystemMonoFont(const QString &activeUiFont, const QStringList &installed) {
    if (!activeUiFont.isEmpty() && QFontDatabase::isFixedPitch(activeUiFont))
        return activeUiFont;

    const QString fcFam = readFontconfigFamily();
    if (const QString matched = matchInstalledFamily(fcFam, installed);
        !matched.isEmpty() && QFontDatabase::isFixedPitch(matched)) {
        return matched;
    }

    const QString fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont).family().trimmed();
    if (!fixed.isEmpty() && !fixed.contains(','))
        return fixed;

    return QStringLiteral("monospace");
}

QStringList buildAvailableFonts(const QStringList &installed, const QString &systemFont,
                                const QString &fontFamily) {
    static const QStringList subVariantSuffixes{
        QStringLiteral(" ExtraLight"), QStringLiteral(" UltraLight"),
        QStringLiteral(" SemiBold"),   QStringLiteral(" DemiBold"),
        QStringLiteral(" ExtraBold"),  QStringLiteral(" Condensed"),
        QStringLiteral(" Compressed"), QStringLiteral(" Regular"),
        QStringLiteral(" Medium"),     QStringLiteral(" Light"),
        QStringLiteral(" Heavy"),      QStringLiteral(" Black"),
        QStringLiteral(" Ultra"),      QStringLiteral(" SemBd"),
        QStringLiteral(" Thin"),       QStringLiteral(" Hair"),
        QStringLiteral(" Book"),       QStringLiteral(" Bold"),
        QStringLiteral(" Eight"),      QStringLiteral(" Four"),
        QStringLiteral(" Med"),        QStringLiteral(" Ret"),
        QStringLiteral(" Two"),
    };

    QSet<QString> installedLower;
    installedLower.reserve(installed.size());
    for (const QString &fam : installed)
        installedLower.insert(fam.toLower());

    QStringList out;
    QSet<QString> seenLower;

    auto addUnique = [&](const QString &fam) {
        const QString clean = fam.trimmed();
        if (clean.isEmpty())
            return;
        const QString lower = clean.toLower();
        if (seenLower.contains(lower))
            return;
        seenLower.insert(lower);
        out.append(clean);
    };

    for (const QString &fam : installed) {
        if (fam.isEmpty() || fam.contains(',') || fam.startsWith('.'))
            continue;
        if (fam.startsWith(QStringLiteral("Noto "))
            && fam != QStringLiteral("Noto Sans")
            && fam != QStringLiteral("Noto Sans Mono")
            && fam != QStringLiteral("Noto Serif")
            && !fam.startsWith(QStringLiteral("Noto Sans CJK"))) {
            continue;
        }
        bool isSubVariant = false;
        for (const QString &suffix : subVariantSuffixes) {
            if (fam.endsWith(suffix, Qt::CaseInsensitive)) {
                const QString base = fam.left(fam.size() - suffix.size());
                if (installedLower.contains(base.toLower())) {
                    isSubVariant = true;
                    break;
                }
            }
        }
        if (isSubVariant)
            continue;
        addUnique(fam);
    }

    if (!systemFont.isEmpty())
        addUnique(systemFont);
    if (!fontFamily.isEmpty())
        addUnique(fontFamily);

    std::sort(out.begin(), out.end(), [](const QString &a, const QString &b) {
        const int cmp = a.compare(b, Qt::CaseInsensitive);
        return cmp != 0 ? cmp < 0 : a < b;
    });
    return out;
}

} // namespace

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl,
             const QString &hyprlandEvents)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : directory),
      m_initialAppFont(QGuiApplication::font().family()) {
    refreshFonts();

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    const bool hyprland = directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE");
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl : hyprland ? QStandardPaths::findExecutable("hyprctl") : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_roundingTimeout.stop();
        const auto value = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput()).object().value("int");
        if (code == 0 && status == QProcess::NormalExit && value.isDouble() && value.toInt(-1) >= 0
            && value.toInt() != m_radius) {
            m_radius = value.toInt();
            emit changed();
        }
        if (m_roundingAgain) {
            m_roundingAgain = false;
            refreshRounding();
        }
    });

    const QString events = !hyprlandEvents.isEmpty() ? hyprlandEvents
                         : hyprland ? qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/"
                                          + qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") + "/.socket2.sock"
                                    : QString();
    connect(&m_events, &QLocalSocket::readyRead, this, [this] {
        while (m_events.canReadLine()) {
            if (m_events.readLine().startsWith("configreloaded>>"))
                refreshRounding();
        }
    });
    connect(&m_events, &QLocalSocket::connected, this, [this] {
        m_reconnect.setInterval(1000);
        refreshRounding();
    });
    m_reconnect.setSingleShot(true);
    m_reconnect.setInterval(1000);
    connect(&m_events, &QLocalSocket::disconnected, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_events, &QLocalSocket::errorOccurred, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_reconnect, &QTimer::timeout, this, [this, events] {
        m_reconnect.setInterval(std::min(m_reconnect.interval() * 2, 60000));
        m_events.abort();
        m_events.connectToServer(events, QIODevice::ReadOnly);
    });
    if (!events.isEmpty())
        m_events.connectToServer(events, QIODevice::ReadOnly);
    recomputeDerivedColors();
    refreshRounding();
    reload();
}

Theme::~Theme() {
    m_events.disconnect();
    m_roundingProcess.disconnect();
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::refreshRounding() {
    if (m_hyprctl.isEmpty())
        return;
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingAgain = true;
        return;
    }
    m_roundingProcess.start(m_hyprctl, {"-j", "getoption", "decoration:rounding"});
    m_roundingTimeout.start();
}

Theme::Palette Theme::readThemeColors(const QString &path) {
    Palette palette;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return palette;
    static const QRegularExpression entry(
        R"re(^\s*([a-z0-9_]+)\s*=\s*(["']?)(#[0-9a-fA-F]{6}|light|dark)\2\s*(#.*)?$)re");
    QHash<QString, QString> modes;
    while (!file.atEnd()) {
        const auto match = entry.match(QString::fromUtf8(file.readLine()).trimmed());
        if (!match.hasMatch())
            continue;
        const QString key = match.captured(1), value = match.captured(3);
        if (value.startsWith('#'))
            palette.colors.insert(key, QColor(value));
        else
            modes.insert(key, value);
    }
    for (const QStringList &names : aliases()) {
        for (const QString &name : names.mid(1)) {
            if (!palette.colors.contains(names.first()) && palette.colors.contains(name))
                palette.colors.insert(names.first(), palette.colors.value(name));
        }
    }

    QString mode = modes.value("mode", modes.value("theme_type"));
    if (mode.isEmpty() && QFileInfo::exists(QFileInfo(path).absolutePath() + "/light.mode"))
        mode = "light";
    if (mode.isEmpty() && palette.colors.contains("background")) {
        const QColor bg = palette.colors.value("background");
        mode = bg.red() + bg.green() + bg.blue() > 382 ? "light" : "dark";
    }
    palette.light = mode == "light";
    return palette;
}

QColor Theme::color(const QString &key) const {
    if (const auto it = m_colors.constFind(key); it != m_colors.constEnd())
        return *it;
    return fallbackColors().value(key, fallbackColors().value("foreground"));
}

QVariantMap Theme::colors() const {
    QVariantMap out;
    for (auto it = fallbackColors().begin(); it != fallbackColors().end(); ++it)
        out.insert(it.key(), it.value());
    for (auto it = m_colors.begin(); it != m_colors.end(); ++it)
        out.insert(it.key(), it.value());
    return out;
}

void Theme::recomputeDerivedColors() {
    m_accent = color("accent");
    m_background = color("background");
    m_foreground = color("foreground");
    m_danger = color("red");
    m_success = color("green");
    m_warning = color("yellow");
    m_accentForeground = luminance(m_accent) > .179 ? QColor("#0a0a0c") : QColor("#ffffff");

    m_canvasBackground = m_light ? blend(m_background, QColor("#d9dce2"), 0.25)
                                 : blend(m_background, QColor("#000000"), 0.35);
    m_surface = m_light ? blend(m_background, QColor("#ffffff"), 0.45)
                        : blend(m_background, m_foreground, 0.045);
    m_surfaceElevated = m_light ? blend(m_background, QColor("#ffffff"), 0.72)
                                : blend(m_background, m_foreground, 0.085);
    m_surfaceElevatedHover = blend(m_surfaceElevated, m_foreground, m_light ? 0.07 : 0.09);
    m_surfaceElevatedPressed = blend(m_surfaceElevated, m_foreground, m_light ? 0.12 : 0.15);
    m_surfaceRecessed = m_light ? blend(m_background, m_foreground, 0.06)
                                : blend(m_background, QColor("#000000"), 0.42);
    m_surfaceHover = withAlpha(m_foreground, m_light ? 0.07 : 0.09);
    m_ghostPressed = withAlpha(m_foreground, m_light ? 0.12 : 0.15);
    m_surfaceHighlight = m_light ? withAlpha(QColor("#ffffff"), 0.70)
                                 : withAlpha(QColor("#ffffff"), 0.07);
    m_borderSubtle = withAlpha(m_foreground, m_light ? 0.12 : 0.11);
    m_borderStrong = withAlpha(m_foreground, m_light ? 0.24 : 0.22);
    m_textSecondary = withAlpha(m_foreground, m_light ? 0.74 : 0.72);
    m_textMuted = withAlpha(m_foreground, m_light ? 0.50 : 0.48);
}

int Theme::controlRadius() const {
    return std::clamp(m_radius > 0 ? m_radius : 6, 4, 8);
}

int Theme::panelRadius() const {
    return std::clamp(m_radius > 0 ? m_radius + 2 : 10, 6, 14);
}

void Theme::setFontFamily(const QString &family) {
    const QString clean = family.trimmed();
    if (m_fontFamily == clean)
        return;
    m_fontFamily = clean;
    refreshFonts();
    emit changed();
}

bool Theme::refreshFonts() {
    const QStringList installed = QFontDatabase::families();
    const QString newSystemFont = resolveSystemUiFont(installed, m_initialAppFont);
    const QString matchedCustom = matchInstalledFamily(m_fontFamily, installed);
    const QString newUiFont = matchedCustom.isEmpty() ? newSystemFont : matchedCustom;
    const QString newMonoFont = resolveSystemMonoFont(newUiFont, installed);
    const QStringList newAvailable = buildAvailableFonts(installed, newSystemFont, m_fontFamily);

    const bool changedAny = (newSystemFont != m_systemFont)
                            || (newUiFont != m_uiFont)
                            || (newMonoFont != m_monoFont)
                            || (newAvailable != m_availableFonts);
    m_systemFont = newSystemFont;
    m_uiFont = newUiFont;
    m_monoFont = newMonoFont;
    m_availableFonts = newAvailable;
    return changedAny;
}

void Theme::reload() {
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
        ancestor = QFileInfo(ancestor).absolutePath();
    const QString fontconfigDir = QDir::homePath() + QStringLiteral("/.config/fontconfig");
    const QString fontconfigFile = fontconfigDir + QStringLiteral("/fonts.conf");
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), m_directory,
                           m_directory + "/theme", m_directory + "/theme/colors.toml",
                           fontconfigDir, fontconfigFile};
    candidates.removeDuplicates();
    for (const auto &path : candidates) {
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);
    }

    const Palette palette = readThemeColors(m_directory + "/theme/colors.toml");
    const bool light = palette.colors.isEmpty() ? false : palette.light;
    const bool colorsChanged = (palette.colors != m_colors || light != m_light);
    if (colorsChanged) {
        m_colors = palette.colors;
        m_light = light;
        recomputeDerivedColors();
    }
    const bool fontsChanged = refreshFonts();
    if (colorsChanged || fontsChanged)
        emit changed();
}
