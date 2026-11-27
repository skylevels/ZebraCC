#include <QApplication>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QLocale>
#include <QMessageBox>
#include <QSslSocket>
#include <QSystemTrayIcon>
#include <QTextStream>
#include <QTranslator>
#include <QWinEventNotifier>

#include "notificationpopup.h"
#include "singleinstance.h"
#include "theme.h"
#include "zebra.h"

#include <cstdlib>
#include <exception>

#include <windows.h>

// Diagnostics for the administrator: set the environment variable ZEBRA_LOG to a
// file name and the notifier appends what it does on the network to that file
// (TLS parameters, HTTP status, fault codes, counters). Passwords, auth tokens and
// the text of the mail are never written.
static QFile *logFile = nullptr;

static void logToFile(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (!logFile)
        return;
    const char *level = "debug";
    switch (type) {
    case QtInfoMsg:     level = "info";     break;
    case QtWarningMsg:  level = "warning";  break;
    case QtCriticalMsg: level = "critical"; break;
    case QtFatalMsg:    level = "fatal";    break;
    default: break;
    }
    QTextStream ts(logFile);
    ts << QDateTime::currentDateTime().toString(Qt::ISODateWithMs) << ' ' << level << ' ' << msg << '\n';
    ts.flush();
}

// A crash leaves a line in the log: the exception and where it happened (module and
// offset). zebra.exe keeps its symbol table: in "nm -C -n zebra.exe" the last function
// at or below 0x140000000 + offset is the one. An ordinary exit writes "quitting".
static LPTOP_LEVEL_EXCEPTION_FILTER previousCrashFilter = nullptr;   // the C runtime's

static LONG WINAPI logCrash(EXCEPTION_POINTERS *info)
{
    if (logFile && info && info->ExceptionRecord) {
        const EXCEPTION_RECORD *rec = info->ExceptionRecord;
        HMODULE module = nullptr;
        wchar_t path[MAX_PATH] = L"?";
        quintptr base = 0;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(rec->ExceptionAddress), &module)) {
            GetModuleFileNameW(module, path, MAX_PATH);
            base = reinterpret_cast<quintptr>(module);
        }
        qCritical().noquote() << QStringLiteral("zebra: crashed, exception 0x%1 in %2 at +0x%3")
                                 .arg(quint32(rec->ExceptionCode), 8, 16, QLatin1Char('0'))
                                 .arg(QFileInfo(QString::fromWCharArray(path)).fileName())
                                 .arg(reinterpret_cast<quintptr>(rec->ExceptionAddress) - base, 0, 16);
    }
    // Then everything goes on as it would without this filter.
    return previousCrashFilter ? previousCrashFilter(info) : EXCEPTION_CONTINUE_SEARCH;
}


int main(int argc, char *argv[])
{

    Q_INIT_RESOURCE(systray);

    QApplication app(argc, argv);

    const QString logName = qEnvironmentVariable("ZEBRA_LOG");
    if (!logName.isEmpty()) {
        logFile = new QFile(logName);
        if (logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            qInstallMessageHandler(logToFile);
            // How the program ended: quit, crash or an uncaught C++ exception.
            previousCrashFilter = SetUnhandledExceptionFilter(logCrash);
            std::set_terminate([] {
                qCritical() << "zebra: crashed, uncaught C++ exception";
                std::abort();
            });
            QObject::connect(&app, &QCoreApplication::aboutToQuit, [] { qInfo() << "zebra: quitting"; });
        }
    }

    //qRegisterMetaType<inf>();

    QCoreApplication::setOrganizationName("BadgerSoftware");
    QCoreApplication::setOrganizationDomain("chtz.ru");
    QCoreApplication::setApplicationName("ZebraTray");

    // TLS is done by Windows itself (Schannel): it is patched by Windows Update and
    // uses the Windows certificate store. No OpenSSL DLLs are needed or looked for.
    if (!QSslSocket::setActiveBackend(QStringLiteral("schannel")))
        qWarning() << "zebra: Schannel TLS backend is not available, using" << QSslSocket::activeBackend();
    qInfo() << "zebra: started, Qt" << qVersion() << "TLS backend" << QSslSocket::activeBackend();

//    QTranslator qtTranslator;
//    qtTranslator.load("qt_" + QLocale::system().name(),
//                      QLibraryInfo::location(QLibraryInfo::TranslationsPath));
//    app.installTranslator(&qtTranslator);



    // The translation comes from the resources or from the folder of the program,
    // never from the current directory, which may be anything at autostart.
    QTranslator translator;
    const QString translation = "zebra_"+QLocale::system().name();
    if (translator.load(translation, ":/lang")
            || translator.load(translation, QCoreApplication::applicationDirPath()))
        app.installTranslator(&translator);

    // Light or dark, as Windows is set; switches along with it.
    Theme::apply(app);

    // One copy per Windows user (see singleinstance.h). A second copy started in the
    // same session tells the first one and quits; one in another session says so.
    SingleInstance instance;
    if (instance.status() == SingleInstance::RunningInThisSession) {
        qInfo() << "zebra: already running in this session, handing over and quitting";
        instance.activateRunning();
        return 0;
    }
    if (instance.status() == SingleInstance::RunningInOtherSession) {
        qInfo() << "zebra: already running in another session of this user, quitting";
        // The same notice as everywhere else; the program quits when it has faded out.
        NotificationPopup notice;
        QObject::connect(&notice, &NotificationPopup::closed, &app, &QCoreApplication::quit);
        notice.showNotice(QCoreApplication::translate("Zebra", "Zebra is already running"),
                          QObject::tr("Zebra is already running in another Windows session "
                                      "of this user. Only one copy is started per user."),
                          NotificationPopup::Info, 10000);
        return app.exec();
    }


//    QMessageBox::critical(0, QObject::tr("Systray"),
//                          QLocale::system().name());

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        QMessageBox box(QMessageBox::Critical, QObject::tr("Systray"),
                        QObject::tr("I couldn't detect any system tray "
                                    "on this system."));
        box.setIconPixmap(QIcon(QStringLiteral(":/icons/tray-error.svg")).pixmap(QSize(40, 40)));
        box.exec();
        return 1;
    }
    QApplication::setQuitOnLastWindowClosed(false);

    Zebra window;
    if (instance.activationEvent()) {
        QWinEventNotifier *notifier = new QWinEventNotifier(instance.activationEvent(), &window);
        QObject::connect(notifier, &QWinEventNotifier::activated, &window, &Zebra::anotherCopyStarted);
    }
    return app.exec();
}
