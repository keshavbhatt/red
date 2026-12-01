#include "app/application.h"

#include "app/localization.h"
#include "app/logging.h"
#include "app/single_instance.h"
#include "app/version.h"
#include "core/chromium_flags.h"
#include "core/log_sink.h"
#include "core/logging.h"
#include "core/settings/settings.h"
#include "core/storage_policy.h"
#include "core/theme/theme_service.h"
#include "platform/platform_info.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QLocale>
#include <QStandardPaths>
#include <QTextStream>

#include <cmath>

using namespace Qt::StringLiterals;

namespace red::app {

Application::Application(int& argc, char** argv)
    : QApplication(argc, argv)
{
    // Identity first: QSettings, QStandardPaths and the log location derive from it.
    setApplicationName(QString::fromLatin1(version::kApplicationName));
    setApplicationDisplayName(QString::fromLatin1(version::kDisplayName));
    setApplicationVersion(QString::fromLatin1(version::kVersion));
    setOrganizationName(QString::fromLatin1(version::kOrganizationName));
    setOrganizationDomain(QString::fromLatin1(version::kOrganizationDomain));
    setDesktopFileName(QString::fromLatin1(version::kDesktopId));
    setWindowIcon(QIcon(u":/icons/red.svg"_s));
    setQuitOnLastWindowClosed(false); // MainWindow decides (close-to-tray)

    const CliParseResult parsed = parseCliOptions(arguments());
    QTextStream out(stdout);
    if (!parsed.ok()) {
        QTextStream(stderr) << parsed.errorText << '\n';
        m_exitCode = 2;
        return;
    }
    if (parsed.helpRequested) {
        out << parsed.helpText;
        m_exitCode = 0;
        return;
    }
    if (parsed.versionRequested) {
        out << applicationName() << ' ' << applicationVersion() << " (" << version::kGitRevision << ")\n";
        m_exitCode = 0;
        return;
    }
    m_cli = parsed.options;
    applyIdentity();
    setupLogging();

    m_instance = std::make_unique<SingleInstance>(instanceKeyFor(m_cli.profile), this);
    if (!m_instance->isPrimary()) {
        m_exitCode = forwardToPrimary() ? 0 : 1;
        return;
    }
    connect(m_instance.get(), &SingleInstance::commandReceived, this, &Application::dispatchCommand);

    m_settings = std::make_unique<core::Settings>();
    if (initializeLocalization(m_translator, m_settings->interfaceLanguage(), QLocale::system().uiLanguages())) {
        installTranslator(&m_translator);
    }
    m_theme = std::make_unique<core::ThemeService>(*m_settings);
    applyChromiumFlags();
    honourClearSessionMarker();

    qCInfo(core::lcCore).noquote() << u"red %1 (%2) profile=%3 on %4"_s.arg(
        QString::fromLatin1(version::kVersion), QString::fromLatin1(version::kGitRevision),
        m_cli.profile.isEmpty() ? u"default"_s : m_cli.profile, platform::describeHost());
    qCInfo(core::lcCore) << "settings:" << m_settings->fileName() << "log:" << core::LogSink::logFilePath();
}

Application::~Application()
{
    if (m_gpuTrialActive) {
        QFile::remove(gpuProbeMarkerPath());
    }
    if (m_settings) {
        m_settings->sync();
    }
}

void Application::applyIdentity()
{
    // A named profile gets its own settings file, data and cache directories
    // simply by changing the application name.
    if (!m_cli.profile.isEmpty()) {
        setApplicationName(u"%1-%2"_s.arg(QString::fromLatin1(version::kApplicationName), m_cli.profile));
    }
}

void Application::setupLogging()
{
    core::LogSink::install();
    if (m_cli.noLogFile) {
        return;
    }
    core::LogSink::setLogFile(m_cli.logFile.value_or(core::LogSink::defaultLogFilePath()));
}

QString Application::gpuProbeMarkerPath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/gpu-probe"_s;
}

void Application::evaluateGpuStability()
{
    // W-ADR-032: detect a GPU that brings the app down early. Under Automatic we
    // drop a probe marker; a clean quit (and the stability timer) removes it.
    // Finding it at startup means the previous trial crashed before proving
    // stable — after two strikes we fall back to software rendering.
    const auto accel = m_settings->hardwareAcceleration();
    const QString marker = gpuProbeMarkerPath();
    const bool crashedTrial = QFile::exists(marker);
    QFile::remove(marker);

    if (crashedTrial && accel == core::HardwareAcceleration::Auto && !m_settings->gpuAutoDisabled()) {
        const int strikes = m_settings->gpuProbeStrikes() + 1;
        if (strikes >= 2) {
            m_settings->setGpuAutoDisabled(true);
            m_settings->setGpuProbeStrikes(0);
            m_settings->setGpuFallbackNotice(true);
            qCWarning(lcApp) << "GPU proved unstable across" << strikes
                             << "starts; falling back to software rendering";
        } else {
            m_settings->setGpuProbeStrikes(strikes);
            qCWarning(lcApp) << "GPU trial did not reach stability; strike" << strikes << "of 2";
        }
    }
    if (accel == core::HardwareAcceleration::Auto && !m_settings->gpuAutoDisabled()) {
        QDir().mkpath(QFileInfo(marker).absolutePath());
        QFile file(marker);
        if (file.open(QIODevice::WriteOnly)) {
            file.close();
        }
        m_gpuTrialActive = true;
    }
}

void Application::markGpuStable()
{
    if (m_gpuTrialActive) {
        QFile::remove(gpuProbeMarkerPath());
        m_settings->setGpuProbeStrikes(0);
        m_gpuTrialActive = false;
        qCInfo(lcApp) << "GPU stable; probe cleared";
    }
}

void Application::applyChromiumFlags()
{
    // Must happen before the first QWebEngineProfile is created.
    evaluateGpuStability();
    const QString existing = qEnvironmentVariable("QTWEBENGINE_CHROMIUM_FLAGS");
    QStringList ours =
        core::chromiumFlags(m_settings->hardwareAcceleration(), m_settings->gpuAutoDisabled(),
                            m_settings->hardwareVideoDecode(), m_settings->middleClickScroll());
    // In a snap we pass --no-sandbox here (isolation comes from snap
    // confinement, W-ADR-008) and merge the user's value so the expert escape
    // hatch keeps working inside the snap.
    if (qEnvironmentVariableIsSet("SNAP")) {
        ours << u"--no-sandbox"_s;
    }
    const double scale = m_settings->interfaceScale();
    if (std::abs(scale - 1.0) > 0.001) {
        ours << u"--force-device-scale-factor=%1"_s.arg(scale, 0, 'g', 4);
    }
    const QString merged = core::mergeChromiumFlags(existing, ours);
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", merged.toUtf8());
    qCInfo(lcApp) << "chromium flags:" << merged;
}

void Application::honourClearSessionMarker()
{
    // Settings → "Sign out and clear session" leaves this marker; the profile
    // directories are removed here, before the web engine touches them.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    const QString marker = dataDir + u"/clear-session"_s;
    if (!QFile::exists(marker)) {
        return;
    }
    qCInfo(lcApp) << "clearing session as requested";
    core::removeDirectorySafely(dataDir + u"/profile"_s, {dataDir});
    core::removeDirectorySafely(cacheDir + u"/profile"_s, {cacheDir});
    QFile::remove(marker);
}

bool Application::forwardToPrimary()
{
    bool allSent = true;
    for (const QJsonObject& command : commandsFor(m_cli)) {
        allSent = m_instance->sendToPrimary(command) && allSent;
    }
    qCInfo(lcApp) << (allSent ? "forwarded commands to running instance"
                              : "failed to reach running instance");
    return allSent;
}

core::Settings& Application::settings()
{
    return *m_settings;
}

core::ThemeService& Application::themeService()
{
    return *m_theme;
}

SingleInstance& Application::singleInstance()
{
    return *m_instance;
}

void Application::dispatchCommand(const QJsonObject& command)
{
    const QString name = command.value(QLatin1StringView(cmd::kKey)).toString();
    qCDebug(lcApp) << "command:" << name;
    if (name == QLatin1StringView(cmd::kRaise)) {
        Q_EMIT raiseRequested();
    } else if (name == QLatin1StringView(cmd::kOpen)) {
        Q_EMIT openRequested(command.value(QLatin1StringView(cmd::kUrlKey)).toString());
    } else if (name == QLatin1StringView(cmd::kDownload)) {
        Q_EMIT downloadRequested(command.value(QLatin1StringView(cmd::kUrlKey)).toString());
    } else if (name == QLatin1StringView(cmd::kTv)) {
        Q_EMIT tvModeRequested();
    } else if (name == QLatin1StringView(cmd::kMusic)) {
        Q_EMIT musicModeRequested();
    } else if (name == QLatin1StringView(cmd::kSettings)) {
        Q_EMIT settingsRequested();
    } else if (name == QLatin1StringView(cmd::kQuit)) {
        Q_EMIT quitRequested();
    } else {
        qCWarning(lcApp) << "unknown command" << name;
    }
}

} // namespace red::app
