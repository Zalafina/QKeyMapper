#include <QApplication>
#include <QDir>
#include <QTimer>
#include "qkeymapper_qt_compat.h"
#include "automation/qkm_demo_mode.h"
#include "automation/qkm_demo_host.h"
#include "automation/qkm_demo_setup.h"
#include <memory>
#include "qkeymapper.h"
#include "diagnostics/crash_monitor.h"
#include "gamepad/qkm_gamepad_manager.h"
#include "qkeymapper_worker.h"
#include "interception_worker.h"
#ifdef SINGLE_APPLICATION
#include "singleapp/singleapplication.h"
#endif
#ifdef LOGOUT_TOFILE
#include <QDateTime>
#include <QMutexLocker>
#include <QRegularExpression>
#endif

#ifdef QT_DEBUG
#ifdef VLD_DETECT
#include "vld.h"
#endif
#endif

using namespace QKeyMapperConstants;

#ifdef LOGOUT_TOFILE
namespace {
constexpr qint64 LOG_FILE_MAX_SIZE = 100LL * 1024 * 1024;
constexpr int LOG_FILE_MAX_COUNT = 10;
// Immutable log names are initialized before the message handler and retain process lifetime.
const QString LOG_DIRECTORY_NAME = QStringLiteral("log"); // clazy:exclude=non-pod-global-static
const QString ACTIVE_LOG_FILE_NAME = QStringLiteral("QKeyMapper.log"); // clazy:exclude=non-pod-global-static

static QMutex logfile_mutex;

bool writeLogLine(const QString &filePath, const QByteArray &logLine, bool *fileOpened = nullptr)
{
    if (fileOpened != nullptr) {
        *fileOpened = false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append)) {
        return false;
    }

    if (fileOpened != nullptr) {
        *fileOpened = true;
    }

    qint64 totalWritten = 0;
    const qint64 logLineSize = logLine.size();
    while (totalWritten < logLineSize) {
        const qint64 written = file.write(logLine.constData() + totalWritten, logLineSize - totalWritten);
        if (written <= 0) {
            file.close();
            return false;
        }
        totalWritten += written;
    }

    const bool flushed = file.flush();
    file.close();
    return flushed;
}

QString createArchiveLogFilePath(const QDir &logDirectory)
{
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz"));
    const QString archiveBaseName = QStringLiteral("QKeyMapper_%1").arg(timestamp);
    QString archivePath = logDirectory.filePath(archiveBaseName + QStringLiteral(".log"));

    int suffix = 1;
    while (QFileInfo::exists(archivePath)) {
        archivePath = logDirectory.filePath(
            QStringLiteral("%1_%2.log").arg(archiveBaseName).arg(suffix++));
    }

    return archivePath;
}

bool isArchiveLogFile(const QString &fileName)
{
    static const QRegularExpression archiveNamePattern(
        QStringLiteral("^QKeyMapper_\\d{8}_\\d{6}_\\d{3}(?:_\\d+)?\\.log$"));
    return archiveNamePattern.match(fileName).hasMatch();
}

void cleanupOldLogFiles(const QDir &logDirectory, const QString &activeLogPath)
{
    const QFileInfoList candidates = logDirectory.entryInfoList(
        QStringList{QStringLiteral("QKeyMapper_*.log")}, QDir::Files, QDir::Name);
    QFileInfoList archiveFiles;
    for (const QFileInfo &fileInfo : candidates) {
        if (isArchiveLogFile(fileInfo.fileName())) {
            archiveFiles.append(fileInfo);
        }
    }

    int totalLogFileCount = archiveFiles.size();
    if (QFileInfo::exists(activeLogPath)) {
        ++totalLogFileCount;
    }

    for (const QFileInfo &fileInfo : archiveFiles) {
        if (totalLogFileCount <= LOG_FILE_MAX_COUNT) {
            break;
        }
        if (!QFile::remove(fileInfo.absoluteFilePath())) {
            break;
        }
        --totalLogFileCount;
    }
}
}

void outputMessage(QtMsgType type, const QMessageLogContext &context, const QString &msg);
void outputMessage(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    Q_UNUSED(context)

    QString level;
    switch(type)
    {
    case QtDebugMsg:
        level = QString("[D]");
        break;

    case QtInfoMsg:
        level = QString("[I]");
        break;

    case QtWarningMsg:
        level = QString("[W]");
        break;

    case QtCriticalMsg:
        level = QString("[E]");
        break;

    case QtFatalMsg:
        level = QString("[F]");
    }

//    QString context_info = QString("File:(%1) Line:(%2)").arg(QString(context.file)).arg(context.line);
    QString current_date_time = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
    QString current_date = QString("[%1]").arg(current_date_time);
    QString message = QString("%1%2 %3").arg(current_date, level, msg);
    QByteArray logLine = message.toUtf8();
    logLine.append("\r\n");

    QMutexLocker locker(&logfile_mutex);

    QDir applicationDirectory(QCoreApplication::applicationDirPath());
    if (applicationDirectory.mkpath(LOG_DIRECTORY_NAME)) {
        QDir logDirectory(applicationDirectory.filePath(LOG_DIRECTORY_NAME));
        const QString activeLogPath = logDirectory.filePath(ACTIVE_LOG_FILE_NAME);
        const qint64 activeLogSize = QFileInfo(activeLogPath).size();
        QString archiveLogPath;
        bool rotated = false;

        if (activeLogSize > 0
            && (activeLogSize >= LOG_FILE_MAX_SIZE
                || logLine.size() > LOG_FILE_MAX_SIZE - activeLogSize)) {
            archiveLogPath = createArchiveLogFilePath(logDirectory);
            rotated = QFile::rename(activeLogPath, archiveLogPath);
        }

        bool activeLogOpened = false;
        bool logWritten = writeLogLine(activeLogPath, logLine, &activeLogOpened);
        if (!logWritten && rotated && !activeLogOpened) {
            logWritten = writeLogLine(archiveLogPath, logLine);
        }

        static bool cleanupOnStartup = true;
        if (logWritten && (cleanupOnStartup || rotated)) {
            cleanupOldLogFiles(logDirectory, activeLogPath);
            cleanupOnStartup = false;
        }
    }

#ifdef QT_NO_DEBUG
#else
    fprintf(stderr, "%s\n", message.toLocal8Bit().constData());
#endif
}
#endif

#if 0
void updateQtDisplayEnvironment(void)
{
    int nScreenWidth = GetSystemMetrics(SM_CXSCREEN);
    //    HWND hwd = GetDesktopWindow();
    HDC hdc = GetDC(NULL);
    int width = GetDeviceCaps(hdc, DESKTOPHORZRES);
    int height = GetDeviceCaps(hdc, DESKTOPVERTRES);
    Q_UNUSED(height);
    double dWidth = static_cast<double>(width);
    double dScreenWidth = static_cast<double>(nScreenWidth);
    double scale = dWidth / dScreenWidth;
    ReleaseDC(NULL, hdc);

#ifdef DEBUG_LOGOUT_ON
    qDebug() << "Original QT_SCALE_FACTOR ->" << qgetenv("QT_SCALE_FACTOR");
#endif

    bool Flag_4K = false;

    if (scale < 1.10) {
        if (dWidth >= 3840) {
            qputenv("QT_SCALE_FACTOR", "1.5");
            qputenv("WINDOWS_SCALE_FACTOR", "4K_1.0");
            Flag_4K = true;
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "Set QT_SCALE_FACTOR to [1.5] for screen ->" << width << "*" << height;
#endif
        }
        else if (dWidth >= 2560) {
            qputenv("QT_SCALE_FACTOR", "1.25");
            qputenv("WINDOWS_SCALE_FACTOR", "2K_1.0");
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "Set QT_SCALE_FACTOR to [1.25] for screen ->" << width << "*" << height;
#endif
        }
        else {
            qputenv("QT_SCALE_FACTOR", "1");
            qputenv("WINDOWS_SCALE_FACTOR", "1K_1.0");
#ifdef DEBUG_LOGOUT_ON
            qDebug() << "set QT_SCALE_FACTOR to [1] for screen ->" << width << "*" << height;
#endif
        }
    }
    else if (1.24 <= scale &&  scale <= 1.26) {
        if (dWidth >= 3840) {
            Flag_4K = true;
            qunsetenv("QT_SCALE_FACTOR");
            qputenv("WINDOWS_SCALE_FACTOR", "4K_1.25");
        }
        else if (dWidth >= 2560) {
            qunsetenv("QT_SCALE_FACTOR");
            qputenv("WINDOWS_SCALE_FACTOR", "2K_1.25");
        }
        else {
            qunsetenv("QT_SCALE_FACTOR");
            qputenv("WINDOWS_SCALE_FACTOR", "1K_1.25");
        }
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "Updated QT_SCALE_FACTOR ->" << qgetenv("QT_SCALE_FACTOR") << ", for screen ->" << width << "*" << height;
#endif
    }
    else if (1.49 <= scale &&  scale <= 1.51) {
        if (dWidth >= 3840) {
            Flag_4K = true;
            qunsetenv("QT_SCALE_FACTOR");
            qputenv("WINDOWS_SCALE_FACTOR", "4K_1.5");
        }
        else if (dWidth >= 2560) {
            qunsetenv("QT_SCALE_FACTOR");
            qputenv("WINDOWS_SCALE_FACTOR", "2K_1.5");
        }
        else {
            qunsetenv("QT_SCALE_FACTOR");
            qputenv("WINDOWS_SCALE_FACTOR", "1K_1.5");
        }
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "Updated QT_SCALE_FACTOR ->" << qgetenv("QT_SCALE_FACTOR") << ", for screen ->" << width << "*" << height;
#endif
    }
    else {
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "Original screen scale ->" << scale << "," << "Screen [" << width << "*" << height <<"], do not need to set QT_SCALE_FACTOR.";
#endif
    }

#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
    if (Flag_4K == true) {
        QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::Ceil);
    }
    else {
        QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    }
#endif
#if (QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)) && (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
}
#endif

void setupQtScaleEnvironment(const QString &program_dir)
{
    QString config_file_path = program_dir + "/" + CONFIG_FILENAME;
    QSettings settingFile(config_file_path, QSettings::IniFormat);
    QKeyMapperQtCompat::setIniCodecUtf8(settingFile);
    int display_scale = settingFile.value(DISPLAY_SCALE, DISPLAY_SCALE_DEFAULT).toInt();

    int nScreenWidth = GetSystemMetrics(SM_CXSCREEN);
    HDC hdc = GetDC(NULL);
    int width = GetDeviceCaps(hdc, DESKTOPHORZRES);
    int height = GetDeviceCaps(hdc, DESKTOPVERTRES);
    Q_UNUSED(height);
    double dWidth = static_cast<double>(width);
    double dScreenWidth = static_cast<double>(nScreenWidth);
    double system_scale_value = dWidth / dScreenWidth;
    ReleaseDC(NULL, hdc);

    double scale_value = 0;
    if (display_scale != DISPLAY_SCALE_DEFAULT) {
        scale_value = QKeyMapperConstants::displayScaleEnumToFactor(display_scale);
        qputenv("QT_SCALE_FACTOR", QByteArray::number(scale_value));
        system_scale_value = scale_value;
    }

#ifdef DEBUG_LOGOUT_ON
    if (scale_value > 0) {
        qDebug() << "[setupQtScaleEnvironment] Set QT_SCALE_FACTOR from DisplayScale setting value ->" << scale_value;
    }
#endif

    QKeyMapper::setDisplayScaleValue(system_scale_value);

    double startup_scale = 1.0;
    if (scale_value > 0.0) {
        startup_scale = scale_value;
    } else {
        QByteArray envScale = qgetenv("QT_SCALE_FACTOR");
        if (!envScale.isEmpty()) {
            bool ok = false;
            double v = envScale.toDouble(&ok);
            if (ok && v > 0.0 && qIsFinite(v)) {
                startup_scale = v;
            } else {
                qputenv("QT_SCALE_FACTOR", QByteArrayLiteral("1"));
            }
        }
    }
    QKeyMapper::setStartupGlobalScaleFactor(startup_scale);

#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
    // Standardize HighDpiScaleFactorRoundingPolicy to PassThrough across all scaling modes.
    // This honors exact OS fractional scaling (e.g. 150%) linearly instead of forcibly rounding to 200%.
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
}

#ifdef QKM_REQUIRE_ADMIN
static bool IsProcessRunAsAdmin()
{
    BOOL isRunAsAdmin = FALSE;
    PSID adminGroupSid = NULL;

    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(
            &ntAuthority,
            2,
            SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS,
            0, 0, 0, 0, 0, 0,
            &adminGroupSid))
    {
        CheckTokenMembership(NULL, adminGroupSid, &isRunAsAdmin);
        FreeSid(adminGroupSid);
    }

    return (isRunAsAdmin != FALSE);
}
#endif

int main(int argc, char *argv[])
{
    QStringList startupArguments;
    for (int index = 1; index < argc; ++index) startupArguments.append(QString::fromLocal8Bit(argv[index]));
    const auto startupPurpose = QkmAutomation::parseStartupPurpose(startupArguments);
    if (!QkmAutomation::initializeStartupPurpose(startupPurpose)) return ERROR_INVALID_PARAMETER;
    if (startupPurpose == QkmAutomation::StartupPurpose::ConfigurationOnly) QkmAutomation::prepareInheritedDemoSetup();
#ifdef QKM_REQUIRE_ADMIN
    if (!IsProcessRunAsAdmin()) {
        // Priority 1: Read LanguageIndex from keymapdata.ini (user's saved preference)
        int languageIndex = -1;
        QString programPath = QString::fromLocal8Bit(argv[0]);
        QFileInfo fileInfo(programPath);
        QString configFilePath = fileInfo.absolutePath() + "/" + CONFIG_FILENAME;
        QSettings settings(configFilePath, QSettings::IniFormat);
        QKeyMapperQtCompat::setIniCodecUtf8(settings);
        if (settings.contains(LANGUAGE_INDEX)) {
            int index = settings.value(LANGUAGE_INDEX).toInt();
            if (index >= LANGUAGE_CHINESE && index <= LANGUAGE_JAPANESE) {
                languageIndex = index;
            }
        }

        const wchar_t *msg = nullptr;
        const wchar_t *title = nullptr;

        if (languageIndex == LANGUAGE_ENGLISH) {
            msg = L"QKeyMapper requires administrator privileges to run. Please restart the program as an administrator.";
            title = L"QKeyMapper - Insufficient Privileges";
        } else if (languageIndex == LANGUAGE_JAPANESE) {
            msg = L"QKeyMapper は管理者権限で実行する必要があります。管理者として再起動してください。";
            title = L"QKeyMapper - 権限不足";
        } else if (languageIndex == LANGUAGE_CHINESE) {
            msg = L"QKeyMapper 需要以管理员权限运行，请以管理员身份重新启动程序。";
            title = L"QKeyMapper - 权限不足";
        } else {
            // Priority 2: Fallback to system UI language
            LANGID langId = GetUserDefaultUILanguage();
            WORD primaryLangId = PRIMARYLANGID(langId);
            if (primaryLangId == LANG_JAPANESE) {
                msg = L"QKeyMapper は管理者権限で実行する必要があります。管理者として再起動してください。";
                title = L"QKeyMapper - 権限不足";
            } else if (primaryLangId == LANG_CHINESE) {
                msg = L"QKeyMapper 需要以管理员权限运行，请以管理员身份重新启动程序。";
                title = L"QKeyMapper - 权限不足";
            } else {
                msg = L"QKeyMapper requires administrator privileges to run. Please restart the program as an administrator.";
                title = L"QKeyMapper - Insufficient Privileges";
            }
        }

        MessageBoxW(NULL, msg, title, MB_OK | MB_ICONERROR);
        return ERROR_ELEVATION_REQUIRED;
    }
#endif

    if (startupPurpose == QkmAutomation::StartupPurpose::DemoHost) return QkmAutomation::runDemoHost(argc, argv);

#ifdef LOGOUT_TOFILE
    QkmDiagnostics::Session diagnostics(QT_VERSION_STR, "diagnostic");
#else
    QkmDiagnostics::Session diagnostics(QT_VERSION_STR, "standard");
#endif
    {
        const QString directory = QString::fromWCharArray(QkmDiagnostics::applicationDirectory());
        if (!directory.isEmpty()) {
            QSettings settings(QDir(directory).filePath(QString::fromLatin1(CONFIG_FILENAME)), QSettings::IniFormat);
            QKeyMapperQtCompat::setIniCodecUtf8(settings);
            const QString enabled = settings.value(QStringLiteral("CrashDiagnosticsHangEnabled"), true).toString().trimmed().toLower();
            bool validTimeout = false;
            const uint timeout = settings.value(QStringLiteral("CrashDiagnosticsHangTimeoutSeconds"), 30).toUInt(&validTimeout);
            QkmDiagnostics::configureHang(enabled != QStringLiteral("false") && enabled != QStringLiteral("0"),
                                         validTimeout ? timeout : QkmDiagnostics::DefaultHangSeconds);
        }
    }
    QkmDiagnostics::markProgress();
    if (!QkmAutomation::configurationOnlyDemo()) SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);

    if (QOperatingSystemVersion::current() < QOperatingSystemVersion::Windows10) {
        qputenv("QT_OPENGL", "software");
        qputenv("QT_ANGLE_PLATFORM", "d3d9");
    }

    qSetMessagePattern("%{time [hh:mm:ss.zzz]} %{message}");

    // Check if a scaling factor argument is passed to the program.
    bool scale_from_param = false;
    if (argc > 1) {  // Ensure at least one additional argument is passed
        QString argument = QString(argv[1]);
#ifdef DEBUG_LOGOUT_ON
        qDebug().nospace() << "Program argument count=" << argc << ", argument1=" << argument;
#endif
        if (argument.startsWith("--scale=")) {
            QString scaleValue = argument.mid(QString("--scale=").length());
            scale_from_param = true;

            bool ok = false;
            double paramScale = scaleValue.toDouble(&ok);
            if (ok && paramScale > 0.0 && qIsFinite(paramScale)) {
                qputenv("QT_SCALE_FACTOR", scaleValue.toUtf8());
                QKeyMapper::setStartupGlobalScaleFactor(paramScale);
                QKeyMapper::setDisplayScaleValue(paramScale);
            } else {
                qputenv("QT_SCALE_FACTOR", QByteArrayLiteral("1"));
                QKeyMapper::setStartupGlobalScaleFactor(1.0);
            }

            if (scaleValue == "1.0") {
                int nScreenWidth = GetSystemMetrics(SM_CXSCREEN);
                HDC hdc = GetDC(NULL);
                int width = GetDeviceCaps(hdc, DESKTOPHORZRES);
                double dWidth = static_cast<double>(width);
                double dScreenWidth = static_cast<double>(nScreenWidth);
                double system_scale_value = dWidth / dScreenWidth;
                ReleaseDC(NULL, hdc);

                QKeyMapper::setDisplayScaleValue(system_scale_value);
            }

#ifdef DEBUG_LOGOUT_ON
            qDebug() << "Passed scale parameter ->" << scaleValue;
#endif
        }
    }

    if (!scale_from_param) {
        QString programPath = QString::fromLocal8Bit(argv[0]);
        QFileInfo fileInfo(programPath);
        QString programDir = fileInfo.absolutePath();
        setupQtScaleEnvironment(programDir);
    }

#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
    // Standardize HighDpiScaleFactorRoundingPolicy to PassThrough across all scaling modes.
    // This honors exact OS fractional scaling (e.g. 150%) linearly instead of forcibly rounding to 200%.
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif

#ifdef LOGOUT_TOFILE
    QString applicationName = QString(argv[0]);
    applicationName.chop(QFileInfo(applicationName).fileName().size());
    QApplication::setApplicationName(applicationName + "QKeyMapper.exe");
#else
    QApplication::setApplicationName(QString(argv[0]));
#endif
    QApplication::setOrganizationName("AsukaVoV");
#ifdef DEBUG_LOGOUT_ON
    qDebug() << "ApplicationName ->" << QApplication::applicationName();
#endif
#ifdef SINGLE_APPLICATION
    QkmDiagnostics::markProgress();
    std::unique_ptr<QApplication> application;
    if (QkmAutomation::configurationOnlyDemo()) application = std::make_unique<QApplication>(argc, argv);
    else application = std::make_unique<SingleApplication>(argc, argv);
    QApplication &app = *application;
#else
    QApplication app(argc, argv);
#endif
    QkmDiagnostics::markProgress();
    QkmCrashMonitor crashMonitor(&app);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &crashMonitor, []() {
        QkmDiagnostics::markPhase(QkmDiagnostics::Stopping);
    });

    if (QDir::currentPath() != QCoreApplication::applicationDirPath()) {
        QDir::setCurrent(QCoreApplication::applicationDirPath());
    }

#ifdef LOGOUT_TOFILE
    qInstallMessageHandler(outputMessage);
    qInfo().noquote() << "==================== QKeyMapper diagnostic session started ====================";
#endif

    // Prefer the QString overload to avoid manual QStyle ownership/lifetime issues.
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setFont(QFont(FONTNAME_ENGLISH, 9));

    QThread::currentThread()->setObjectName("QKeyMapper");

    Interception_Worker * const interception_worker = Interception_Worker::getInstance();;
    // Move Interception_Worker Process to a sub thread
    QThread * const interceptionThread = new QThread();
    interceptionThread->setObjectName("Interception_Worker");
    interception_worker->moveToThread(interceptionThread);
    crashMonitor.watch(interceptionThread, QkmDiagnostics::Interception);
    QObject::connect(interceptionThread, &QThread::started, interception_worker, &Interception_Worker::InterceptionThreadStarted);
    interceptionThread->start();
    QkmDiagnostics::markProgress();

    QKeyMapper_Hook_Proc * const keymapper_hook_proc = QKeyMapper_Hook_Proc::getInstance();
    // Move Hook Process to a sub thread
    QThread * const hookprocThread = new QThread();
    keymapper_hook_proc->moveToThread(hookprocThread);
    hookprocThread->setObjectName("QKeyMapper_Hook_Proc");
    crashMonitor.watch(hookprocThread, QkmDiagnostics::Hook);
    QObject::connect(hookprocThread, &QThread::started, keymapper_hook_proc, &QKeyMapper_Hook_Proc::HookProcThreadStarted);
    QObject::connect(hookprocThread, &QThread::finished, keymapper_hook_proc, &QKeyMapper_Hook_Proc::HookProcThreadFinished);
    hookprocThread->start();
    QkmDiagnostics::markProgress();

    if (!QkmAutomation::configurationOnlyDemo()) {
        QkmGamepadManager::initializeSdlOnMainThread();
    }

    QKeyMapper_Worker * const keymapper_worker = QKeyMapper_Worker::getInstance();
    // Move Worker to a sub thread
    QThread * const workerThread = new QThread();
    keymapper_worker->moveToThread(workerThread);
    workerThread->setObjectName("QKeyMapper_Worker");
    crashMonitor.watch(workerThread, QkmDiagnostics::Worker);
    QObject::connect(workerThread, &QThread::started, keymapper_worker, &QKeyMapper_Worker::threadStarted, Qt::DirectConnection);
    QObject::connect(workerThread, &QThread::finished, keymapper_worker, &QKeyMapper_Worker::threadFinished, Qt::DirectConnection);
    workerThread->start();
    QkmDiagnostics::markProgress();

    QKeyMapper w;
    std::unique_ptr<QkmAutomation::DemoSetupEndpoint> demoSetup;
    if (QkmAutomation::configurationOnlyDemo())
        demoSetup = std::make_unique<QkmAutomation::DemoSetupEndpoint>([&w] { return w.showMcpControlDialog(); }, &w);
    if (QkmAutomation::configurationOnlyDemo()) {
        for (const char *name : {"keymapButton", "installInterceptionButton", "installFakerInputButton", "installViGEmBusButton",
                "uninstallViGEmBusButton", "multiInputDeviceListButton", "checkUpdateButton", "autoStartupCheckBox", "startupAutoMonitoringCheckBox",
                "autoStartMappingCheckBox", "enableVirtualJoystickCheckBox"}) {
            if (auto *control = w.findChild<QWidget *>(QLatin1String(name))) control->setEnabled(false);
        }
    }
    QkmDiagnostics::markProgress();
    QObject::connect(&crashMonitor, &QkmCrashMonitor::diagnosticMessage, &w,
                     [&w](const QString &message) {
        // Diagnostic availability must remain visible when mapping notifications are disabled.
        w.showNotificationPopup(message, PopupNotificationOptions{});
    });
    QObject::connect(&crashMonitor, &QkmCrashMonitor::diagnosticUnavailable, &w,
                     &QKeyMapper::recordExternalDiagnosticUnavailable);
    QObject::connect(&crashMonitor, &QkmCrashMonitor::diagnosticResultObserved, &w,
                     &QKeyMapper::recordExternalDiagnosticResult);
    QTimer::singleShot(0, &w, [&crashMonitor]() {
        QkmDiagnostics::markPhase(QkmDiagnostics::Running);
        crashMonitor.announce();
    });
    w.syncGamepadRuntimeConfigToWorker();
    if (!QkmAutomation::configurationOnlyDemo()) {
        QMetaObject::invokeMethod(keymapper_worker, "onGuiFrontendReady", Qt::QueuedConnection);
    }
    emit QKeyMapper::getInstance()->updateGamepadSelectComboBox_Signal(QKeyMapperConstants::JOYSTICK_INVALID_INSTANCE_ID);
    if (!QkmAutomation::configurationOnlyDemo()) emit QKeyMapper::getInstance()->checkOSVersionMatched_Signal();
#ifndef ENABLE_SYSTEMFILTERKEYS_DEFAULT
    if (!QkmAutomation::configurationOnlyDemo()) emit QKeyMapper::getInstance()->checkFilterKeysEnabled_Signal();
#endif

#ifdef SINGLE_APPLICATION
    if (auto *single = qobject_cast<SingleApplication *>(&app))
        QObject::connect(single, &SingleApplication::showUp, &w, &QKeyMapper::otherInstancesStarted);
#endif

    // QMainWindow window flags
    // Qt::WindowFlags flags = Qt::Window;
    // flags |= Qt::WindowMinMaxButtonsHint;
    // flags |= Qt::WindowCloseButtonHint;
    // w.setWindowFlags(flags);

    if (QKeyMapper::getStartupMinimizedStatus()) {
#ifdef DEBUG_LOGOUT_ON
        qDebug() << "Auto Start Mapping = TRUE, hide QKeyMapper window at startup.";
#endif
    }
    else {
        if (QkmAutomation::configurationOnlyDemo()) w.setAttribute(Qt::WA_ShowWithoutActivating, true);
        w.show();
    }

    int ret = app.exec();
    QkmDiagnostics::markPhase(QkmDiagnostics::Stopping);
    QKeyMapper_Worker::s_MappingInputClosed.storeRelease(true);

    Interception_Worker::interceptionLoopBreak();
    interceptionThread->quit();
    interceptionThread->wait();
    delete interceptionThread;
    QkmDiagnostics::markProgress();

    // Finish callbacks admitted before shutdown while retaining Hook release bookkeeping.
    if (hookprocThread->isRunning()) {
        QMetaObject::invokeMethod(keymapper_hook_proc, [] {}, Qt::BlockingQueuedConnection);
    }

    // Stop gamepad polling and release held gamepad states before draining worker input tasks.
    QMetaObject::invokeMethod(keymapper_worker, "stopGamepadInputForShutdown", Qt::BlockingQueuedConnection);

    // Drain accepted KEY_UP tasks while the GUI, mapping data and worker loop are alive.
    QMetaObject::invokeMethod(keymapper_worker, "setWorkerKeyUnHook", Qt::BlockingQueuedConnection);
    QMetaObject::invokeMethod(keymapper_worker, "shutdownSendInputTasks", Qt::BlockingQueuedConnection);
    QMetaObject::invokeMethod(keymapper_worker, "shutdownGamepadManager", Qt::BlockingQueuedConnection);

    hookprocThread->quit();
    hookprocThread->wait();
    delete hookprocThread;
    QkmDiagnostics::markProgress();

    workerThread->quit();
    workerThread->wait();
    delete workerThread;
    QkmDiagnostics::markProgress();

    if (!QkmAutomation::configurationOnlyDemo()) {
        QkmGamepadManager::shutdownSdlOnMainThread();
    }

    return ret;
}
