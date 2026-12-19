#include <QApplication>
#include <stdio.h>
#include <stdlib.h>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QtGlobal>
#include <cstdlib>

#include "QsLog.h"
#include "QsLogDest.h"
#include "QsLogDestFile.h"
#include "mainwindow.h"
#include "modbusadapter.h"
#include "modbuscommsettings.h"

//Logging Levels
//TraceLevel : 0
//DebugLevel : 1
//InfoLevel : 2
//WarnLevel : 3
//ErrorLevel : 4
//FatalLevel : 5
//OffLevel : 6

namespace {

QString levelName(int level)
{
    switch (level) {
    case QsLogging::TraceLevel: return QStringLiteral("Trace");
    case QsLogging::DebugLevel: return QStringLiteral("Debug");
    case QsLogging::InfoLevel: return QStringLiteral("Info");
    case QsLogging::WarnLevel: return QStringLiteral("Warn");
    case QsLogging::ErrorLevel: return QStringLiteral("Error");
    case QsLogging::FatalLevel: return QStringLiteral("Fatal");
    case QsLogging::OffLevel: return QStringLiteral("Off");
    default: return QStringLiteral("Unknown(%1)").arg(level);
    }
}

void qtMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QString location = context.file ? QStringLiteral("%1:%2").arg(context.file).arg(context.line)
                                          : QStringLiteral("unknown");
    switch (type) {
    case QtDebugMsg:
        QLOG_DEBUG() << "qt_message severity=debug location=" << location << "message=\"" << message << '"';
        break;
    case QtInfoMsg:
        QLOG_INFO() << "qt_message severity=info location=" << location << "message=\"" << message << '"';
        break;
    case QtWarningMsg:
        QLOG_WARN() << "qt_message severity=warning location=" << location << "message=\"" << message << '"';
        break;
    case QtCriticalMsg:
        QLOG_ERROR() << "qt_message severity=critical location=" << location << "message=\"" << message << '"';
        break;
    case QtFatalMsg:
        QLOG_FATAL() << "qt_message severity=fatal location=" << location << "message=\"" << message << '"';
        std::abort();
    }
}

} // namespace

int main(int argc, char *argv[])
{

    //qt dpi warnings
    qputenv("QT_DEVICE_PIXEL_RATIO", "0");
    qputenv("QT_AUTO_SCREEN_SCALE_FACTOR", "1");
    qputenv("QT_SCREEN_SCALE_FACTORS", "1");
    qputenv("QT_SCALE_FACTOR", "1");

    //application startup
    QApplication app(argc, argv);

    const QString configFileName(QStringLiteral("qModMaster.ini"));
    const QString configPath = QFileInfo(configFileName).absoluteFilePath();

    // Read the configured logging level before constructing objects whose
    // startup failures must be recordable. ModbusCommSettings re-reads the
    // same file and keeps its per-field defaults.
    int configuredLevel = QsLogging::InfoLevel;
    {
        QSettings probe(configFileName, QSettings::IniFormat);
        if (probe.contains(QStringLiteral("Var/LoggingLevel")))
            configuredLevel = probe.value(QStringLiteral("Var/LoggingLevel")).toInt();
    }
    const int requestedLevel = configuredLevel;
    const bool levelOutOfRange = configuredLevel < QsLogging::TraceLevel || configuredLevel > QsLogging::OffLevel;
    if (levelOutOfRange)
        configuredLevel = QsLogging::InfoLevel;

    //init the logging mechanism
    QsLogging::Logger& logger = QsLogging::Logger::instance();
    logger.setLoggingLevel(static_cast<QsLogging::Level>(configuredLevel));

    const QString appDirPath = app.applicationDirPath();
    QString sLogPath;
    bool appDirWritable = QFileInfo(appDirPath).isWritable();
    if (appDirWritable) {
        sLogPath = QDir(appDirPath).filePath("QModMaster.log");
    } else {
        // Running as AppImage or from a read-only location: use writable
        // per-user data location so the log file persists after exit.
        const QString writableDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(writableDir);
        sLogPath = QDir(writableDir).filePath("QModMaster.log");
    }
    QsLogging::DestinationPtr fileDestination(QsLogging::DestinationFactory::MakeFileDestination(sLogPath,true,2*1024*1024,5));
    QsLogging::DestinationPtr debugDestination(QsLogging::DestinationFactory::MakeDebugOutputDestination());
    logger.addDestination(debugDestination);

    QString effectiveLogPath = sLogPath;
    if (fileDestination && fileDestination->isValid()) {
        logger.addDestination(fileDestination);
    } else {
        // File logging is best-effort: debug output still works. Warn via
        // that surviving destination (and stderr in QsLogDestFile), then
        // fall back to a writable per-user location.
        QLOG_ERROR() << "log_file_invalid path=" << sLogPath;
        const QString fallbackDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(fallbackDir);
        const QString fallbackPath = QDir(fallbackDir).filePath(QStringLiteral("QModMaster.log"));
        QsLogging::DestinationPtr fallbackDestination(
            QsLogging::DestinationFactory::MakeFileDestination(fallbackPath,true,2*1024*1024,5));
        if (fallbackDestination && fallbackDestination->isValid()) {
            logger.addDestination(fallbackDestination);
            effectiveLogPath = fallbackPath;
            QLOG_WARN() << "log_file_fallback path=" << fallbackPath;
        } else {
            QLOG_ERROR() << "log_file_unavailable fallback_path=" << fallbackPath;
        }
    }

    // Route Qt's own messages (qt messages are otherwise file-invisible)
    // through QsLog. QsLog destinations write via fprintf /
    // OutputDebugString, so this does not recurse.
    qInstallMessageHandler(qtMessageHandler);

    if (levelOutOfRange)
        QLOG_WARN() << "invalid_config_logging_level configured_value=" << requestedLevel
                    << "applied=" << levelName(QsLogging::InfoLevel);

    QLOG_INFO() << "app_start version=1.0.0 qt=" << QT_VERSION_STR
                << "running_qt=" << qVersion()
                << "config_path=" << configPath
                << "log_path=" << effectiveLogPath
                << "level=" << levelName(configuredLevel);

    //Modbus Adapter
    ModbusAdapter modbus_adapt(NULL);
    //Program settings
    ModbusCommSettings settings(configFileName);

    //show main window
    mainWin = new MainWindow(NULL, &modbus_adapt, &settings);
    //connect signals - slots
    QObject::connect(&modbus_adapt, SIGNAL(refreshView()), mainWin, SLOT(refreshView()));
    QObject::connect(mainWin, SIGNAL(resetCounters()), &modbus_adapt, SLOT(resetCounters()));
    mainWin->show();

    const int exitCode = app.exec();
    QLOG_INFO() << "app_exit exit_code=" << exitCode;
    return exitCode;

}
