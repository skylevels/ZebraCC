#include "zebra.h"
#include "ui_zebra.h"
//#ifdef  Q_OS_WIN32
#include "win.h"
//#endif
#include "alarm.h"
#include "messages.h"
#include "inf.h"
#include "tabledelegate.h"
#include "soapreply.h"
#include "settingsui.h"
#include "theme.h"
#include "notificationpopup.h"
#include "appsettings.h"
#include "soaprequest.h"
#include "authguard.h"
#include "browsertabs.h"
#include "version.h"
#include <QMessageBox>
#include <QDebug>


#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QNetworkAccessManager>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegExp>
#include <QScreen>
#include <QSslCipher>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QUrl>

namespace
{
const char kKindProperty[] = "zebraKind";
const char kArgProperty[] = "zebraArg";
const char kGenerationProperty[] = "zebraGeneration";
const char kSslReportedProperty[] = "zebraSslReported";
const char kStartedProperty[] = "zebraStarted";

// The largest answer (a search for 100 conversations plus a folder refresh) is well
// under a megabyte; anything bigger is not something this client asked for.
const qint64 kMaxReplyBytes = 32 * 1024 * 1024;
const int kMaxPendingActions = 20;


// Text for an XML element or a double-quoted attribute.
QString xmlText(const QString &s)
{
  return s.toHtmlEscaped();
}
}


Zebra::Zebra(QWidget* parent): QDialog(parent),
  ui(new Ui::Zebra),  configs()
{
  authGuard = new AuthGuard(&configs);

  ui->setupUi(this);
  decorateSettingsWindow(ui, this);
  // textEdited() fires only when the user types in the field, not on setText().
  connect(ui->linePwd, SIGNAL(textEdited(QString)), this, SLOT(passwordEdited()));

  alarm = new Alarm(this);
  mess = new Messages(this);
  //mess->show();
  setupNetwork();

  createActions();
  createTrayIcon();
  connect(trayIcon, SIGNAL(messageClicked()), this, SLOT(messageClicked()));
  connect(trayIcon, SIGNAL(activated(QSystemTrayIcon::ActivationReason)),
          this, SLOT(iconActivated(QSystemTrayIcon::ActivationReason)));
  connect(trayIconAppt, SIGNAL(activated(QSystemTrayIcon::ActivationReason)),
          this, SLOT(iconActivatedAppt(QSystemTrayIcon::ActivationReason)));

  connect (this, SIGNAL ( addFilter (QString)), mess, SLOT ( filterOK(QString )));

  timerIcon = new QTimer(this);
  connect(timerIcon, SIGNAL(timeout()), this, SLOT(updateTrayIcon()));

  setIcon(0);
  trayIcon->show();
  //trayIconAppt->show();
  this->hide();


  QRect geo =  trayIcon->geometry();
  //qDebug () << "tray"<<geo.left() << geo.right() << geo.top() << geo.bottom();


  QRect rect = QGuiApplication::primaryScreen()->availableGeometry(); // прямоугольник с размерами єкрана
  QPoint center = rect.center(); //координаты центра экрана
  //qDebug () << "tray"<<center.x() << center.y() << geo.x() << geo.y() ;
  int x = 0, y = 0;

  // tray 1490 1513 1012 1049
  // tray 839 504

  if ((center.x() > geo.x()) && (center.y() > geo.y())) { //left up
    x = geo.right() ;
    y = geo.bottom();
  }
  if ((center.x() < geo.x()) && (center.y() < geo.y())) { //right down
    x = geo.right() - alarm->width();
    y = geo.bottom() - alarm->height() - 60;
  }
  if ((center.x() > geo.x()) && (center.y() < geo.y())) { //left down
    x = geo.right() + 60 ;
    y = geo.bottom() - alarm->height();
  }
  if ((center.x() < geo.x()) && (center.y() > geo.y())) { //right up
    x = geo.right() - alarm->width();
    y = geo.bottom();
  }
  alarm->setGeometry(x, y, alarm->width(), alarm->height());
  initSettings();

  QIcon icon = QIcon(":/icons/tray-reminder.svg");
  trayIconAppt->setIcon(icon);
  trayIconAppt->show();
  trayIconAppt->hide();

  //sendAuth();
  timer = new QTimer(this);
  connect(timer, SIGNAL(timeout()), this, SLOT(timerupdate()));
  timer->start(ui->spinBox->value() * 1000);


  //trayIconAppt->setIcon(QIcon(":/icons/tray-reminder.svg"));

  //    timerIcon->start(800); // update it every 2 seconds
  //    timerIcon->stop();


  sendSearch();

  if (authStopped()) {
    // Stopped in an earlier run and still stopped: say why nothing is being checked.
    // A little later, so that the tray icon is already in place for the notification.
    setIcon(1);
    QTimer::singleShot(2000, this, SLOT(showAuthStopped()));
  }

}


Zebra::~Zebra()
{
  saveSettings();
  delete popup;
  delete authGuard;
  delete ui;
}

void Zebra::setupNetwork()
{
  if (nam)
    return;
  nam = new QNetworkAccessManager(this);
  zimbraHardenManager(nam);
  connect(nam, SIGNAL(finished(QNetworkReply*)),
          this, SLOT(replyFinished(QNetworkReply*)));
  connect(nam, SIGNAL(sslErrors(QNetworkReply*,QList<QSslError>)),
          this, SLOT(sslErrors(QNetworkReply*,QList<QSslError>)));
}


void Zebra::setVisible(bool visible)
{
//#ifdef DBG
//  qDebug() << "setVisible(bool visible)";
//#endif
  minimizeAction->setEnabled(visible);
  maximizeAction->setEnabled(!isMaximized());
  restoreAction->setEnabled(isMaximized() || !visible);
  QDialog::setVisible(visible);
}

void Zebra::closeEvent(QCloseEvent* event)
{
//#ifdef DBG
//  qDebug() << "closeEvent";
//#endif
  if (trayIcon->isVisible()) {
    hide();
    event->ignore();
  }
}

//bool Zebra::eventFilter(QObject *obj, QEvent *ev)
//{
//    qDebug() << obj->objectName();
//}

void Zebra::timerupdate()
{
//#ifdef DBG
//  qDebug() << "Timer:";
//#endif
  if (_error_cnt < 3)
    sendSearch();
  if (alarm->isVisible())
    alarm->upd();
}

void Zebra::setIconAppt(int index)
{
  qDebug() << "setIcon";
  QIcon icon = QIcon(":/icons/tray-reminder.svg");
  trayIconAppt->setIcon(icon);
  if (index > 0)
    trayIconAppt->show();
  else
    trayIconAppt->hide();
  //setWindowIcon(icon);
}

void Zebra::setIconAppt(QString str)
{
#ifdef DBG
  qDebug() << "setIconAppt: " << str.isEmpty()<< trayIconAppt->isVisible() << alarm->isHidden();;
#endif
  trayIconAppt->setToolTip(str);
  if (str.isEmpty()) {
    if (trayIconAppt->isVisible())
      trayIconAppt->hide();
    if (!alarm->isHidden())
      alarm->hide();
#ifdef DBG
    qDebug() << "setIconAppt tray wind " << trayIconAppt->isVisible() << alarm->isHidden();
#endif
  } else {
    if (!trayIconAppt->isVisible()) {
      trayIconAppt->show();
    }
    if (alarm->isHidden())
      alarm->show();
#ifdef DBG
    qDebug() << "setIconAppt tray wind " << trayIconAppt->isVisible() << alarm->isHidden();
#endif
  }

}

void Zebra::showMessages(bool l)
{
  if (l) {
    if (mess->isHidden())
      mess->show();
    emit addFilter(filterSummary());
  } else {
    if (mess->isVisible()) {
      mess->hide();
      emit addFilter(filterSummary());
    }
  }
}


void Zebra::setIcon(int index)
{
#ifdef DBG
  qDebug() << "setIcon" << index;
#endif
  IconN = index;
  QIcon icon;
  if ((index != 7) && (index != 5))
    if (timerIcon->isActive())
      timerIcon->stop();
  switch (index) {
    case 0:
      icon = QIcon(":/icons/tray-offline.svg");//grey: not connected
      break;
    case 1:
      icon = QIcon(":/icons/tray-error.svg");//red: error
      break;
    case 2:
      icon = QIcon(":/icons/tray-ok.svg");//green: connected
      break;
    case 5:
      trayIconAppt->setIcon(QIcon(":/icons/tray-reminder.svg"));//appointment
      break;
    case 7:
      icon = QIcon(":/icons/tray-mail.svg");//new mail
      break;
    case 9:
      icon = QIcon(":/icons/tray-mail.svg");
      break;
    default:
      break;
  }
  trayIcon->setIcon(icon);
  setWindowIcon(icon);
}

void Zebra::iconActivated(QSystemTrayIcon::ActivationReason reason)
{
//#ifdef DBG
//  qDebug() << "iconActivated";
//  qDebug() << reason;
//#endif
  switch (reason) {
    case QSystemTrayIcon::Trigger:
      if (authStopped())
        showAuthStopped();   // "check now" cannot work: remind why
      else
        sendSearch();
      break;
    case QSystemTrayIcon::DoubleClick:
      signInToWebClient();
      break;
    case QSystemTrayIcon::MiddleClick:
      //showNormal();
      showMessage();
      break;
    default:
      ;
  }
}

void Zebra::iconActivatedAppt(QSystemTrayIcon::ActivationReason reason)
{
//#ifdef DBG
//  qDebug() << "iconActivatedAppt";
//  qDebug() << reason;
//#endif
  switch (reason) {
    case QSystemTrayIcon::Trigger:
      alarm->setVisible(alarm->isHidden());
      //sendMess();
      break;
    case QSystemTrayIcon::DoubleClick:
      //showMessage();
      //viewMail();
      break;
    case QSystemTrayIcon::MiddleClick:
      //showNormal();
      //showMessage();
      break;
    default:
      ;
  }
}

void Zebra::showMessage()
{
//#ifdef DBG
//  qDebug() << "showMessage";
//#endif
  //QSystemTrayIcon::MessageIcon icon = QSystemTrayIcon::MessageIcon(
  //QIcon(":/images/zebrablack.svg").);
  trayIcon->showMessage("", "");
}

void Zebra::messageClicked()
{
//#ifdef DBG
//  qDebug() << "messageClicked";
//#endif
  if (_authToken != "") {
    //QDesktopServices::openUrl(QUrl("http://*/service/preauth?isredirect=1&authtoken=" + _authToken, QUrl::TolerantMode));
  }
  //QMessageBox::information(0, tr("Systray"),
  //tr("Sorry, I already gave what help I could.\n"
  //"Maybe you should try asking a human?"));
}

// Marks one filter field as empty, valid or broken; returns the error of a broken one.
QString Zebra::checkFilterField(QPlainTextEdit *field)
{
  const QString pattern = AppSettings::senderFilterPattern(field->toPlainText());
  if (pattern.isEmpty()) {
    Theme::setFieldState(field, "");
    return QString();
  }
  QRegExp rx(pattern, Qt::CaseInsensitive, QRegExp::RegExp2);
  if (!rx.isValid()) {
    Theme::setFieldState(field, "error");
    return rx.errorString();
  }
  Theme::setFieldState(field, "ok");
  return QString();
}

void Zebra::changeRX()
{
  const QString whiteError = checkFilterField(ui->rxWhite);
  const QString blackError = checkFilterField(ui->rxBlack);
  if (!whiteError.isEmpty() || !blackError.isEmpty()) {
    setInfo(!whiteError.isEmpty() ? tr("White list: %1").arg(whiteError)
            : tr("Black list: %1").arg(blackError), "error");
    _filterErrorShown = true;
  } else if (_filterErrorShown) {
    // Only take back what the filter put there.
    _filterErrorShown = false;
    if (authStopped())
      setInfo(tr("Sign-in stopped: the server did not accept the login or password"), "error");
    else
      setInfo("");
  }
}

// What the mail list window shows under the list.
QString Zebra::filterSummary() const
{
  QStringList parts;
  const QString white = ui->rxWhite->toPlainText().trimmed();
  const QString black = ui->rxBlack->toPlainText().trimmed();
  if (!white.isEmpty())
    parts << tr("white list %1").arg(white);
  if (!black.isEmpty())
    parts << tr("black list %1").arg(black);
  return parts.join(QStringLiteral("; "));
}

// The status line in the header of the settings: TLS parameters, a wrong filter, a
// stopped sign-in. It takes the place of the subtitle, so the window keeps its size.
void Zebra::setInfo(const QString &text, const char *tone)
{
  ui->labelInfo->setText(text);
  ui->labelInfo->setToolTip(Theme::plainToolTip(text));
  ui->labelInfo->setVisible(!text.isEmpty());
  ui->labelSubtitle->setVisible(text.isEmpty());
  Theme::setTone(ui->labelInfo, tone);
}

// All notifications go through the program's own popup (see notificationpopup.h).
NotificationPopup *Zebra::notificationPopup()
{
  if (!popup) {
    // No parent: the settings window it would belong to is hidden most of the time.
    popup = new NotificationPopup(nullptr);
    connect(popup, &NotificationPopup::clicked, this, &Zebra::messageClicked);
  }
  return popup;
}

void Zebra::notify(const QString &title, const QString &text, int kind, int msecs)
{
  notificationPopup()->showNotice(title, text, NotificationPopup::Kind(kind), msecs, trayIcon->geometry());
}

// Another copy of the program was started in this Windows session and has quit.
void Zebra::anotherCopyStarted()
{
  qInfo() << "zebra: another copy was started in this session and has quit";
  if (isVisible()) {
    raise();
    activateWindow();
    return;
  }
  notify(tr("Zebra is already running"),
         tr("Its icon is in the notification area next to the clock."),
         NotificationPopup::Info, 8000);
}

void Zebra::createActions()
{
//#ifdef DBG
//  qDebug() << "createActions";
//#endif
  minimizeAction = new QAction(tr("&Hide"), this);
  connect(minimizeAction, SIGNAL(triggered()), this, SLOT(hide()));

  maximizeAction = new QAction(tr("Ma&ximize"), this);
  connect(maximizeAction, SIGNAL(triggered()), this, SLOT(showMaximized()));

  restoreAction = new QAction(tr("&Settings"), this);
  connect(restoreAction, SIGNAL(triggered()), this, SLOT(showNormal()));

  quitAction = new QAction(tr("&Quit"), this);
  connect(quitAction, SIGNAL(triggered()), qApp, SLOT(quit()));

  // The same as a double click on the icon: the open web client tab, or a sign-in.
  viewAction = new QAction(tr("Open in &browser"), this);
  connect(viewAction, &QAction::triggered, this, &Zebra::signInToWebClient);

  messviewAction = new QAction(tr("&View mail"), this);
  connect(messviewAction, SIGNAL(triggered()), this, SLOT(viewmessMail()));

}

void Zebra::createTrayIcon()
{
//#ifdef DBG
//  qDebug() << "createTrayIcon";
//#endif
  trayIconMenu = new QMenu(this);
  trayIconMenu->addAction(viewAction);
  trayIconMenu->addAction(messviewAction);
  trayIconMenu->addAction(minimizeAction);
  //trayIconMenu->addAction(maximizeAction);
  trayIconMenu->addAction(restoreAction);
  trayIconMenu->addSeparator();
  trayIconMenu->addAction(quitAction);
  trayIconMenu->setDefaultAction(viewAction);

  trayIcon = new QSystemTrayIcon(this);
  trayIcon->setContextMenu(trayIconMenu);
  trayIconAppt = new QSystemTrayIcon(this);
}

void Zebra::acceptOK()
{
  const bool changed = (settings["URL"] != ui->lineSrv->text().trimmed()) ||
                       (settings["Account"] != loginFieldValue()) ||
                       (settings["Password"] != ui->linePwd->text().trimmed());
  if (changed) {
    _authToken = "";
    _sessionID = "";
    _error = "";
    _error_cnt = 0;
    _reauth_cnt = 0;
    _pendingActions.clear();
    // Answers still on their way belong to the old account: drop them.
    abortRequests();
    setIcon(0);
  }
  // The stop after rejected sign-ins is lifted when the password has been entered
  // anew - even the very same one, typing in the field is what counts - or when the
  // server or the login was changed. Pressing OK alone does not lift it.
  if (changed || _passwordEdited) {
    const bool wasStopped = authStopped();
    authGuard->reset();
    _error = "";
    _error_cnt = 0;
    _reauth_cnt = 0;
    if (wasStopped) {
      setInfo("");
      trayIcon->setToolTip(tr("Zimbra notification"));
      setIcon(0);
    }
  }
  _passwordEdited = false;
  saveSettings();
  if (authStopped()) {
    showAuthStopped();
    return;
  }
  sendSearch();
}

void Zebra::acceptNO()
{
  fillAccountFields();
  _passwordEdited = false;
}

void Zebra::fillAccountFields()
{
  // A user who has not set the server or the login gets the defaults of this PC.
  const QString server = settings.value("URL", "");
  const QString login = settings.value("Account", "");
  ui->lineSrv->setText(server.isEmpty() ? _installDefaults.server : server);
  ui->lineLgn->setText(login.isEmpty() ? AppSettings::loginTemplate(_installDefaults.domain) : login);
  // "@domain": the user name goes in front of it (see decorateSettingsWindow()).
  if (!AppSettings::loginHasUserName(ui->lineLgn->text()))
    ui->lineLgn->setCursorPosition(0);
  ui->linePwd->setText(settings.value("Password", ""));
}

QString Zebra::loginFieldValue() const
{
  // "@domain" with no user name in front is not a login: it is stored as none at all,
  // so the program does not try to sign in with it and asks for it at the next start.
  const QString login = ui->lineLgn->text().trimmed();
  return AppSettings::loginHasUserName(login) ? login : QString();
}

void Zebra::passwordEdited()
{
  _passwordEdited = true;
}

bool Zebra::authStopped() const
{
  return authGuard->stopped();
}

void Zebra::showAuthStopped()
{
  if (!authStopped())
    return;
  const QString brief = tr("Sign-in stopped: the server did not accept the login or password");
  trayIcon->setToolTip(brief);
  setInfo(brief, "error");
  notify(tr("Sign-in stopped"),
                        tr("The server did not accept the login or password. After %1 failed attempts "
                           "in a row Zebra has stopped signing in, so that the account does not get "
                           "locked. Check the login and enter the password again in Settings: mail "
                           "checking will resume.").arg(int(AuthGuard::MaxFailures)),
         NotificationPopup::Warning, 30000);
}

void Zebra::about()
{
  //ui->widget->hide();

  if (ui->stackedWidget->currentIndex() == 0) {
    ui->stackedWidget->setCurrentIndex(1);
  } else {
    ui->stackedWidget->setCurrentIndex(0);
  }


}

void Zebra::runBrw(const QString& auth)
{
  QString authstr = "https://" + settings.value("URL") + auth;


  if (settings.value("Browser", "").trimmed().isEmpty()) {
    QDesktopServices::openUrl(QUrl(authstr, QUrl::TolerantMode));
    return;
  }
  bool mail_server = true;
  QString brw = settings.value("Browser", "");
  if (brw.contains("$mail_server$", Qt::CaseInsensitive)) {
    brw = brw.replace("$mail_server$", authstr, Qt::CaseInsensitive);
    mail_server = false;
  }
  QStringList opt = brw.replace(" -", " -$%-").split(" -");
  QStringList options;
  QString str;

  if (1 == opt.size()) { // параметры отсутсвуют
    if (mail_server)
      options.append(authstr);

  } else // есть параметры
    for (int i = 1; i < opt.size(); ++i) {
      str = opt.at(i);
      if (i == opt.size() - 1) {
        options.append(str.replace("$%-", " -").trimmed().split(' '));
        if (mail_server)
          options.append(authstr);
      } else {
        options.append(str.replace("$%-", " -").trimmed().split(' '));
      }
    }
  // The command line is not written to the debug output: it carries the auth token.

  QProcess process;
  //process.startDetached(settings.value("Browser", ""),QStringList() << " -k " << "https://"+ settings.value("URL") +auth);
  process.startDetached(opt.at(0), options);
}


void Zebra::viewMail()
{
#ifdef Q_OS_WIN
  if (showBrowser()) {
    qInfo() << "zebra: brought the open web client window to the front";
    return;
  }
#endif
  openWebClient(QString());
}

// One message in the web client. An open browser window is not reused here: it would
// show the mailbox, not this message.
void Zebra::viewMessage(const QString &id)
{
  if (id.isEmpty()) {
    viewMail();
    return;
  }
  openWebClient(webClientMessageQuery(id));
}

// Opens the web client in a new browser tab, in the browser's own Zimbra session. query
// (e.g. "app=mail&view=list&id=257") is handed on to the web client.
//
// Never with our token through /service/preauth: that puts a new sign-in cookie into
// the browser, every Zimbra tab already open there fails on it and signs out, and the
// sign-out takes the new tab's session along (seen on Zimbra 10.1.21). Without a
// session the browser gets the Zimbra login page, which keeps the link (login.jsp)
// and opens it after the login.
void Zebra::openWebClient(const QString &query)
{
  qInfo() << "zebra: opening the web client," << (query.isEmpty() ? "mailbox" : "one message");
  runBrw(query.isEmpty() ? QString() : "/?" + query);
}

// A double click on the tray icon: the mailbox, signed in with our token, so that no
// login is asked for. Only when no tab of the web client is open in a browser: the
// sign-in costs those tabs their session (see openWebClient()). An open one, current
// or not, is brought to the front instead.
void Zebra::signInToWebClient()
{
  const BrowserTabs::Result open
    = BrowserTabs::activateWebClientTab(BrowserTabs::knownBrowsers(settings.value("Browser", "")));
  if (open == BrowserTabs::Result::Activated) {
    qInfo() << "zebra: brought the open web client tab to the front";
    return;
  }
  if (open == BrowserTabs::Result::Unknown || _authToken.isEmpty()) {
    // A browser window whose tabs could not be seen may hold the web client, so no
    // sign-in: the plain address, in the browser's own session. The same when we are
    // not signed in at this moment (a login is on its way, or it has been stopped).
    qInfo() << "zebra:" << (open == BrowserTabs::Result::Unknown ? "the tabs of a browser window could not be seen,"
                                                                 : "no token at hand,");
    openWebClient(QString());
    return;
  }
  qInfo() << "zebra: opening the web client, mailbox, signed in with our token";
  runBrw(webClientSignInPath(_authToken));
  // Since Zimbra 8.7.11 a token given to /service/preauth is good for one use only:
  // the server revokes it and issues another one to the browser. From now on this
  // token belongs to the browser, so log in again for our own polling.
  _authToken = "";
  sendSearch();
}

void Zebra::viewmessMail()
{
  emit addFilter(filterSummary());
  mess->setVisible(mess->isHidden());

}



void Zebra::changeBrowser()
{
  QString str = QFileDialog::getOpenFileName(nullptr, "Open Dialog", "", "*.exe");
  if (!str.isEmpty()) {
    ui->lineBrw->setText(str);

  }
}

void Zebra::updateTrayIcon()
{
  if (ord) {
    trayIcon->setIcon(QIcon(":/icons/tray-ok.svg"));
    ord = 0;
  } else {
    trayIcon->setIcon(QIcon(":/icons/tray-mail.svg"));
    ord = 1;
  }

}

void Zebra::initSettings()
{

  _authToken = "";
  _msgget = 40;
  _error = "";
  _error_cnt = 0;
  _reauth_cnt = 0;

  //Заносим в settings значения из реестра
  settings["Accounts"] = QString(QByteArray::fromBase64( configs.value("Accounts", "").toByteArray()));

  settings["URL"] = QString(QByteArray::fromBase64(
                              configs.value("URL",
                                  QString(QString("").toUtf8().toBase64())).toByteArray()));
  settings["Account"] = QString(QByteArray::fromBase64( configs.value("Account", "").toByteArray()));

  // The password is kept encrypted with Windows DPAPI ("PasswordDP"). The original Zebra
  // (deepbadger/Zebra, up to 1.0.1) stored it merely Base64-encoded ("Password"): read
  // that once and convert.
  bool passwordLost = false;
  if (configs.contains("PasswordDP")) {
    bool ok = false;
    const QByteArray plain = unprotectForCurrentUser(
                               QByteArray::fromBase64(configs.value("PasswordDP").toByteArray()), &ok);
    settings["Password"] = ok ? QString::fromUtf8(plain) : QString();
    passwordLost = !ok;   // e.g. the profile was copied to another PC or user
  } else {
    settings["Password"] = QString(QByteArray::fromBase64( configs.value("Password", "").toByteArray()));
    if (configs.contains("Password"))
      storePassword(settings.value("Password", ""));
  }



  // Older versions had one filter with a black/white switch: it becomes one of two lists.
  AppSettings::migrateSenderFilter(configs);
  // The very first start: autorun and the sound are on by default.
  const bool firstRun = AppSettings::takeFirstRun(configs);
  if (firstRun)
    qInfo() << "zebra: first start, autorun and the new-mail sound are on by default";

  settings["Browser"] = QString(QByteArray::fromBase64( configs.value("Browser", "").toByteArray()));
  settings["RXWhite"] = QString(QByteArray::fromBase64( configs.value("RXWhite", "").toByteArray()));
  settings["RXBlack"] = QString(QByteArray::fromBase64( configs.value("RXBlack", "").toByteArray()));
  settings["Sound"] = configs.value("Sound", "true").toString();
  settings["Window"] = configs.value("Window", "false").toString();
  settings["Timeout"] = configs.value("Timeout", "60").toString();
  settings["hashmessages"] = configs.value("hashmessages", "").toString();
  settings["countmsg"] = configs.value("countmsg", "0").toString();


  // What the administrator has set for every user of this PC (the installers write it).
  QSettings machine(QString::fromLatin1(AppSettings::kMachineKey), QSettings::NativeFormat);
  _installDefaults = AppSettings::readInstallDefaults(machine);
  if (!_installDefaults.server.isEmpty() || !_installDefaults.domain.isEmpty())
    qInfo() << "zebra: defaults of this PC: server" << _installDefaults.server << "domain" << _installDefaults.domain;
  // A typo in a group policy shows up here rather than as a silently empty field.
  const QString givenServer = machine.value("DefaultServer").toString().trimmed();
  const QString givenDomain = machine.value("DefaultDomain").toString().trimmed();
  if (!givenServer.isEmpty() && _installDefaults.server.isEmpty())
    qWarning() << "zebra: DefaultServer of this PC is not a server name, ignored:" << givenServer;
  if (!givenDomain.isEmpty() && _installDefaults.domain.isEmpty())
    qWarning() << "zebra: DefaultDomain of this PC is not a mail domain, ignored:" << givenDomain;

  //Запоняем значениями элементы управления окна
  fillAccountFields();
  ui->lineBrw->setText(settings.value("Browser", ""));
  ui->rxWhite->setPlainText(settings.value("RXWhite", ""));
  ui->rxBlack->setPlainText(settings.value("RXBlack", ""));
  ui->spinBox->setValue(settings.value("Timeout", "60").toInt());

  if ((settings.value("Window", "false") == "true")) {
    ui->checkBox->setChecked(true);
  }
  if ((settings.value("Sound", "true") == "true")) {
    ui->checkBox_2->setChecked(true);
  }
  if ((settings.value("URL", "") == "") || (settings.value("Account", "") == "") || passwordLost) {
    showNormal();
  }

  trayIcon->setToolTip(tr("Zimbra notification"));
  setInfo("");

  QSettings autorun("HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", QSettings::NativeFormat);
  // On the very first start this also registers the program to start with Windows
  // (autoRun_slot runs on the change); later only what the user chose counts.
  if (autorun.value( "ZebraTray", "").toString() != "" || firstRun) {
    ui->autoRun->setChecked(true);
  }
  restoreGeometry(configs.value("Geometry", "").toByteArray());
  alarm->restoreGeometry(configs.value("GeometryAppt", "").toByteArray());
  mess->restoreGeometry(configs.value("GeometryMess", "").toByteArray());

}

void Zebra::storePassword(const QString &password)
{
  if (password.isEmpty()) {
    configs.remove("PasswordDP");
    configs.remove("Password");
    return;
  }
  const QByteArray blob = protectForCurrentUser(password.toUtf8());
  if (blob.isEmpty()) {
    // DPAPI refused: leave what is stored as it is rather than write a readable copy.
    qWarning() << "zebra: cannot protect the password with DPAPI, it was not saved";
    return;
  }
  configs.setValue("PasswordDP", blob.toBase64());
  configs.remove("Password");
}

void Zebra::saveSettings()
{
  settings["URL"] = ui->lineSrv->text().trimmed();
  settings["Account"] = loginFieldValue();
  settings["Password"] = ui->linePwd->text().trimmed();
  settings["Browser"] = ui->lineBrw->text();
  settings["RXWhite"] = ui->rxWhite->toPlainText();
  settings["RXBlack"] = ui->rxBlack->toPlainText();
  settings["Timeout"] = QString("%1").arg(ui->spinBox->value());

  if (ui->checkBox_2->checkState() == Qt::Checked) {
    settings["Sound"] = "true";
  } else {
    settings["Sound"] = "false";
  }

  if (ui->checkBox->checkState() == Qt::Checked) {
    settings["Window"] = "true";
  } else {
    settings["Window"] = "false";
  }

  configs.setValue("URL", settings.value("URL", "").toUtf8().toBase64());
  configs.setValue("Account", settings.value("Account", "").toUtf8().toBase64());
  storePassword(settings.value("Password", ""));
  configs.setValue("Browser", settings.value("Browser", "").toUtf8().toBase64());
  configs.setValue("RXWhite", settings.value("RXWhite", "").toUtf8().toBase64());
  configs.setValue("RXBlack", settings.value("RXBlack", "").toUtf8().toBase64());
  configs.setValue("Timeout", settings.value("Timeout", "60"));
  configs.setValue("Sound", settings.value("Sound", "true"));
  configs.setValue("Window", settings.value("Window", "false"));
  configs.setValue("Geometry", saveGeometry());
  configs.setValue("GeometryAppt", alarm->saveGeometry());
  configs.setValue("GeometryMess", mess->saveGeometry());
  // The "ignore SSL errors" switch is gone: the certificate is always verified.
  configs.remove("SSL");

}



void Zebra::autoRun_slot()
{
#ifdef Q_OS_WIN32
  //Добавляем в автозагрузку пользователя
  QSettings autorun("HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", QSettings::NativeFormat);
  if (ui->autoRun->isChecked()) {
    // Quoted: an unquoted path with spaces lets Windows start "C:\Program.exe" instead.
    autorun.setValue("ZebraTray", "\"" + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + "\"");
    autorun.sync();

    ui->autoRun->setToolTip(tr("Disable autorun"));
  } else {
    autorun.remove("ZebraTray");
    ui->autoRun->setToolTip(tr("Enable autorun"));
  }
#endif
}

// https://<server from the settings><path>, or an invalid URL when the server field
// holds anything but a host name with an optional port.
QUrl Zebra::serviceUrl(const QString &path) const
{
  return zimbraServiceUrl(settings.value("URL", ""), path);
}

bool Zebra::soapSend(const QString &body, RequestKind kind, const QString &arg)
{
  const QUrl url = serviceUrl(QStringLiteral("/service/soap/"));
  if (!url.isValid()) {
    connectionLost(tr("Invalid server name: %1").arg(settings.value("URL", "")));
    return false;
  }

  // All transport rules (TLS, no redirects, no cookies) are in zimbraSoapRequest().
  const QNetworkRequest request = zimbraSoapRequest(url);

  QNetworkReply *reply = nam->post(request, body.toUtf8());
  reply->setProperty(kKindProperty, int(kind));
  reply->setProperty(kArgProperty, arg);
  reply->setProperty(kGenerationProperty, _generation);
  reply->setProperty(kStartedProperty, QDateTime::currentMSecsSinceEpoch());
  connect(reply, SIGNAL(encrypted()), this, SLOT(replyEncrypted()));
  connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
    if (received > kMaxReplyBytes)
      reply->abort();
  });
  _inFlight[kind]++;
  return true;
}

void Zebra::abortRequests()
{
  _generation++;
  const QList<QNetworkReply *> pending = nam->findChildren<QNetworkReply *>();
  for (QNetworkReply *reply : pending) {
    if (reply->isRunning())
      reply->abort();   // replyFinished() runs, sees the old generation and drops it
  }
  // Do not reuse a TLS session that was set up for the previous server.
  nam->clearConnectionCache();
}

// No usable answer from the mail server: show it the way a dropped connection was shown.
void Zebra::connectionLost(const QString &message)
{
  Theme::setFieldState(ui->lineSrv, "");
  setIcon(0);
  if (!message.isEmpty()) {
    setInfo("");
    notify(tr("Error:"), message, NotificationPopup::Error, 15000);
  }
}

void Zebra::replyEncrypted()
{
  QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
  if (!reply)
    return;

  Theme::setFieldState(ui->lineSrv, "ok");

  const QSslConfiguration tls = reply->sslConfiguration();
  QSslCipher ciph = tls.sessionCipher();
  setInfo(tr("Connected over %1 (%2)").arg(ciph.protocolString(), ciph.name()));
  qInfo().noquote() << "zebra: TLS" << ciph.protocolString() << ciph.name()
                    << "backend" << QSslSocket::activeBackend()
                    << "peer" << tls.peerCertificate().subjectInfo(QSslCertificate::CommonName).join(',');
}

void Zebra::sslErrors(QNetworkReply *reply, const QList<QSslError>& errors)
{
  // Nothing is ignored here on purpose. The request fails, replyFinished() follows.
  QString errorstr;
  for (const QSslError &error : errors)
    errorstr = errorstr + error.errorString() + ". ";
  qWarning().noquote() << "zebra: TLS certificate rejected:" << errorstr;
  reply->setProperty(kSslReportedProperty, true);
  notify(tr("Error:"), errorstr, NotificationPopup::Error, 15000);
  setInfo(errorstr, "error");
}

void Zebra::replyFinished(QNetworkReply *reply)
{
  reply->deleteLater();
  const int kind = reply->property(kKindProperty).toInt();
  if (kind >= 0 && kind < RequestKindCount && _inFlight[kind] > 0)
    _inFlight[kind]--;
  if (reply->property(kGenerationProperty).toInt() != _generation)
    return;   // asked with the previous account settings

  const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  const QByteArray body = reply->readAll();
  qInfo().noquote() << "zebra: request" << kind << "http" << status << "bytes" << body.size()
                    << "ms" << (QDateTime::currentMSecsSinceEpoch() - reply->property(kStartedProperty).toLongLong())
                    << (reply->error() == QNetworkReply::NoError ? QString() : reply->errorString());

  if (status == 0) {
    // No HTTP answer at all: name lookup, connection, TLS or timeout.
    connectionLost(reply->property(kSslReportedProperty).toBool() ? QString() : reply->errorString());
    return;
  }

  // Zimbra reports SOAP faults with HTTP 500 and the fault in the body, so the body
  // decides. Anything that is not a SOAP envelope (a proxy error page, a redirect)
  // did not come from the mail service.
  const SoapReply soap = SoapReply::parse(body);
  if (!soap.isEnvelope) {
    qWarning().noquote() << "zebra: not a SOAP answer:" << soap.parseError;
    connectionLost(QString("HTTP %1 %2").arg(status)
                   .arg(reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString()));
    return;
  }
  doxml(soap, kind, reply->property(kArgProperty).toString());
}

void Zebra::sendAuth()
{
  if (!AppSettings::loginHasUserName(settings.value("Account")) || settings.value("Password").isEmpty())
    return;
  if (_inFlight[AuthRequest] > 0)
    return;   // a login is already on its way
  // Rejected too many times, or the pause after a rejection is not over yet. The
  // pause holds across restarts too: a program started three times in a row must
  // not burn all the attempts within seconds. 80 % of the polling interval,
  // because the timer is not exact; the next tick tries again.
  if (!authGuard->mayAttempt(QDateTime::currentMSecsSinceEpoch(), qint64(ui->spinBox->value()) * 800))
    return;

  // No <session/> here: a login would otherwise open a new server-side session every
  // time, and Zimbra keeps only 5 per account (the oldest, e.g. the web client's, is
  // dropped). The polling request opens one session and keeps reusing it.
  QString BodyAuth = QString("<Envelope xmlns=\"http://www.w3.org/2003/05/soap-envelope\">"
                             "<Header><context xmlns=\"urn:zimbra\">"
                             "<userAgent name=\"Zebra Notifier\" version=\"" ZEBRA_VERSION "\"/></context>"
                             "</Header><Body><AuthRequest xmlns=\"urn:zimbraAccount\">"
                             "<account by=\"name\">%1</account>"
                             "<password>%2</password>"
                             "</AuthRequest></Body></Envelope>")
                     .arg(xmlText(settings.value("Account")), xmlText(settings.value("Password")));

  // The request is never written to the debug output: it holds the password.
  soapSend(BodyAuth, AuthRequest);
}

void Zebra::sendSearch()
{
  if (_authToken == "") {
    sendAuth();
    return;
  }
  if (_inFlight[SearchRequest] > 0)
    return;   // the previous poll has not been answered yet

  QDateTime current = QDateTime::currentDateTime().toUTC();
  qint64 calExpandInstStart = current.addSecs(-(60)).toMSecsSinceEpoch() ;
  qint64 calExpandInstEnd = current.addDays(+7).toMSecsSinceEpoch() ;

  //qDebug() << "time" << current.currentMSecsSinceEpoch() << " "<<calExpandInstStart  << " " <<calExpandInstEnd;

  const QString session = _sessionID.isEmpty()
                          ? QString("<session/>")
                          : QString("<session id=\"%1\">%1</session>").arg(xmlText(_sessionID));

  QString BodySearch = QString("<Envelope xmlns=\"http://www.w3.org/2003/05/soap-envelope\">"
                               "<Header><context xmlns=\"urn:zimbra\"><authToken>%1</authToken>"
                               "%2"
                               "<userAgent name=\"Zebra Notifier\" version=\"" ZEBRA_VERSION "\"/>"
                               "<change token=\"\"/>"
                               "</context></Header>"
                               "<Body><BatchRequest xmlns=\"urn:zimbra\" onerror=\"continue\">"
                               "<SearchRequest types=\"conversation\" recip=\"0\" sortBy=\"dateDesc\" needExp=\"1\" "
                               "limit=\"%3\" offset=\"0\" xmlns=\"urn:zimbraMail\" requestId=\"1\">"
                               "<query>is:unread</query></SearchRequest> "
                               "<SearchRequest xmlns=\"urn:zimbraMail\" types=\"appointment\" sortBy=\"dateAsc\" calExpandInstStart=\"%5\" calExpandInstEnd=\"%4\" requestId=\"2\">"
                               "<query>appt-start: &lt;+7day AND (is:local OR is:remote)</query>"
                               "</SearchRequest>"
                               "<SearchRequest xmlns=\"urn:zimbraMail\" types=\"task\" sortBy=\"dateAsc\" calExpandInstStart=\"%5\" calExpandInstEnd=\"%4\" requestId=\"3\">"
                               "<query>appt-start: &lt;+7day AND (is:local OR is:remote)</query>"
                               "</SearchRequest>"
                               "</BatchRequest></Body></Envelope>")
                       .arg(xmlText(_authToken), session, QString::number(100),
                            QString::number(calExpandInstEnd), QString::number(calExpandInstStart));

  // Not written to the debug output either: it holds the auth token.
  soapSend(BodySearch, SearchRequest);
}

void Zebra::sendDismiss(QString invId)
{
  if (invId.isEmpty()) {
#ifdef DBG
    qDebug() << "Dismiss empty";
#endif
    return;
  }

  if (_authToken == "") {
    // Not logged in at this moment (the token was just handed to the browser or has
    // expired): remember the click and carry it out right after the login.
    if (_pendingActions.size() < kMaxPendingActions)
      _pendingActions.append(qMakePair(int(DismissRequest), invId));
    sendAuth();
    return;
  }

  qint64 now = QDateTime::currentMSecsSinceEpoch();

  QString BodyDismiss = QString("<Envelope xmlns=\"http://www.w3.org/2003/05/soap-envelope\">"
                                "<Header><context xmlns=\"urn:zimbra\"><authToken>%1</authToken></context></Header>"
                                "<Body><DismissCalendarItemAlarmRequest xmlns=\"urn:zimbraMail\">"
                                "<appt dismissedAt=\"%3\" id=\"%2\"/></DismissCalendarItemAlarmRequest>"
                                "</Body></Envelope>")
                        .arg(xmlText(_authToken), xmlText(invId), QString::number(now));

  soapSend(BodyDismiss, DismissRequest, invId);
}

void Zebra::sendRead(QString invId)
{
  if (invId.isEmpty()) {
#ifdef DBG
    qDebug() << "Read empty";
#endif
    return;
  }

  if (_authToken == "") {
    if (_pendingActions.size() < kMaxPendingActions)
      _pendingActions.append(qMakePair(int(ReadRequest), invId));
    sendAuth();
    return;
  }

  //qint64 now = QDateTime::currentMSecsSinceEpoch();
  QString id = invId;
  if (invId.startsWith('-'))
    id = invId.mid(1);

  QString BodyRead = QString("<Envelope xmlns=\"http://www.w3.org/2003/05/soap-envelope\">"
                             "<Header><context xmlns=\"urn:zimbra\"><authToken>%1</authToken></context></Header>"
                             "<Body><MsgActionRequest xmlns=\"urn:zimbraMail\">"
                             "<action id=\"%2\" op=\"read\"/></MsgActionRequest>"
                             "</Body></Envelope>")
                     .arg(xmlText(_authToken), xmlText(id));

  soapSend(BodyRead, ReadRequest, invId);
}

// Sends the clicks that were made while there was no valid token.
// Returns true when something was sent.
bool Zebra::flushPendingActions()
{
  if (_pendingActions.isEmpty() || _authToken == "")
    return false;
  const QList<QPair<int, QString> > actions = _pendingActions;
  _pendingActions.clear();
  for (const QPair<int, QString> &action : actions) {
    if (action.first == DismissRequest)
      sendDismiss(action.second);
    else
      sendRead(action.second);
  }
  return true;
}

void Zebra::addtoFilter(QString s)
{
  // "To black list" in the mail list window: the sender's address joins the black list.
  if (s.isEmpty())
    return;
  QString x = ui->rxBlack->toPlainText().trimmed();

  if (x.contains(s))
    return;


  if (!x.isEmpty())
    x = x + "|";

  ui->rxBlack->setPlainText(x + s);
  settings["RXBlack"] = ui->rxBlack->toPlainText();

  emit addFilter(filterSummary());

}

void Zebra::doxml(const SoapReply& soap, int kind, const QString& arg)
{
  QList <inf_appt> listApptinf;
  QList <inf_mail> listMessage;

  bool startauth = false;
  // Sender filter. The white list, when set, lets through only matching senders; the
  // black list then takes matching senders out. An expression that does not compile
  // is left out (the settings window shows it in red) instead of hiding all mail.
  // Matching is case-sensitive, as it always was. Each line of a field is an expression
  // of its own (see AppSettings::senderFilterPattern()).
  const QString whiteText = AppSettings::senderFilterPattern(ui->rxWhite->toPlainText());
  const QString blackText = AppSettings::senderFilterPattern(ui->rxBlack->toPlainText());
  QRegExp rxWhite(whiteText, Qt::CaseSensitive, QRegExp::RegExp2);
  QRegExp rxBlack(blackText, Qt::CaseSensitive, QRegExp::RegExp2);
  const bool useWhite = !whiteText.isEmpty() && rxWhite.isValid();
  const bool useBlack = !blackText.isEmpty() && rxBlack.isValid();

  if (!soap.serverVersion.isEmpty())
    qInfo().noquote() << "zebra: server version" << soap.serverVersion;

  if (soap.sessionId.length() > 0) {
    _sessionID = soap.sessionId;
  }

  if (soap.changeToken.length() > 0) {
    _changeToken = soap.changeToken;
  }

  if (soap.twoFactorRequired) {
    // The token from such an answer only lets the user type the second factor.
    // Asking again would not help, so stop until the settings are changed.
    _authToken = "";
    _error = tr("This account requires two-factor authentication. Use an application passcode as the password.");
    _error_cnt = 3;
    _pendingActions.clear();
    notify(tr("Error:"), _error, NotificationPopup::Error, 10000);
    setIcon(1);
    return;
  }

  if (soap.authToken.length() > 0) {
    startauth = true;
    _authToken = soap.authToken;
    authGuard->recordSuccess();   // the password works: earlier rejections no longer count
  }

  for (const SoapConversation &conv : soap.conversations) {
    inf_mail message;
    message.setId(conv.id);
    message.setdate(conv.date);
    message.setmid(conv.firstMessageId);
    message.setfrom(conv.address);
    message.setname(conv.name);
    message.setsubject(conv.subject);
    message.setfragment(conv.fragment);
//filter begin
    // The address, the name and the display part of the sender, as before.
    const auto matches = [&](QRegExp &rx) {
      return rx.indexIn(message.getfrom()) >= 0 || rx.indexIn(message.getname()) >= 0
             || rx.indexIn(conv.domain) >= 0;
    };
    const bool shown = (!useWhite || matches(rxWhite)) && (!useBlack || !matches(rxBlack));
//filter end
    if (shown) {
      listMessage.append(message);
    }
  }

  for (const SoapAppointment &item : soap.appointments) {
    inf_appt apptinf;
    apptinf.setmId(item.id);
    apptinf.setmdur(item.duration);
    apptinf.setmname(item.name);
    apptinf.setmloc(item.location);
    apptinf.setmalarmInstStartsave(item.instStart);
    apptinf.setmdueDate(item.instDueDate);
    apptinf.setmalarmInstStart(item.alarmInstStart);
    apptinf.setmnextAlarm(item.nextAlarm);
    if (!apptinf.getmId().isEmpty()) {
      listApptinf.append(apptinf);
    }
  }

  if (soap.faults.length() > 0) {
    bool authGone = true;
    bool authFailed = false;
    QStringList FaultList;
    for (const SoapFault &fault : soap.faults) {
      authGone = authGone && fault.isAuthGone();
      authFailed = authFailed || fault.isAuthFailed();
      FaultList.append(fault.text.isEmpty() ? fault.code : fault.text);
      qWarning().noquote() << "zebra: fault" << fault.code << fault.text;
    }
    _authToken = "";

    if (authGone && _reauth_cnt < 2) {
      // The token has expired or the server revoked it (it does so with a token the
      // browser was opened with). That is routine: log in again quietly, keep what
      // is on the screen and repeat a "mark read"/"dismiss" click that got lost.
      _reauth_cnt++;
      if ((kind == DismissRequest || kind == ReadRequest) && !arg.isEmpty()
          && _pendingActions.size() < kMaxPendingActions)
        _pendingActions.append(qMakePair(kind, arg));
      sendSearch();
      return;
    }

    if (_error_cnt == 0) {
      startauth = true;
    }

    _error_cnt +=  FaultList.length();
    QString errors = FaultList.join(", ");
    _error = errors;
    if (authFailed) {
      // Wrong login or password: do not try again right away, the account may get
      // locked. The next attempt waits for the timer, and there are only a few.
      startauth = false;
      _pendingActions.clear();
      if (kind == AuthRequest) {
        authGuard->recordFailure(QDateTime::currentMSecsSinceEpoch());
        qWarning() << "zebra: sign-in rejected," << authGuard->failures() << "of" << int(AuthGuard::MaxFailures);
      }
    }
    if (authStopped())
      showAuthStopped();
    else
      notify(tr("Error:"), tr("%1").arg(_error), NotificationPopup::Error, 10000);
  } else if (soap.searchResponses > 0) {
    // A clean answer to a poll: whatever went wrong before is over.
    _error = "";
    _error_cnt = 0;
    _reauth_cnt = 0;
  }

  if (soap.dismissedIds.length() > 0) {
    if (alarm->checkCount()) { //есть напоминания
      setIconAppt(alarm->getMsg());
    } else {
      setIconAppt("");
    }
  }

  // The answer to a login carries no mail or calendar data. The lists stay as they
  // are until the search that follows it, otherwise every new login would announce
  // the same unread mail once more.
  if (soap.authToken.isEmpty()) {
    mresult res;
    res = mess->check(listMessage);

    qInfo() << "zebra: unread" << listMessage.size() << "shown/new/removed"
            << res.getsize() << res.getappend() << res.getremove();

    if (res.getsize() > 0) {
      setIcon(7);
      if (!timerIcon->isActive())
        timerIcon->start(500);
      if (ui->checkBox->checkState() == Qt::Checked) {
        showMessages(true);
      } else {
        if(res.getappend()>0) {
          const QList<NotificationPopup::MailLine> mail = mess->summary();
          notificationPopup()->showMail(tr("%n new message(s)", nullptr, int(mail.size())), mail, 10000,
                                        trayIcon->geometry());
        }
      }

      if(res.getappend()>0) {
        if (ui->checkBox_2->checkState() == Qt::Checked) { //***   play sound
          static QByteArray mailWave;   // must outlive the asynchronous playback
          if (mailWave.isEmpty()) {
            QFile wave(":/sound/mail.wav");
            if (wave.open(QIODevice::ReadOnly))
              mailWave = wave.readAll();
          }
          playWaveAsync(mailWave);
        }
      }
    } else {
      if (timerIcon->isActive())
        timerIcon->stop();
      trayIcon->setToolTip(tr("Zimbra notification"));
      setIcon(2);
      showMessages(false);
    }

    mresult resAppt;
    resAppt = alarm->checkAppt(listApptinf);
    qInfo() << "zebra: appointments" << listApptinf.size() << "shown/new/removed/dismissed"
            << resAppt.getsize() << resAppt.getappend() << resAppt.getremove() << resAppt.getblack();
    if (resAppt.getsize() > 0) {
      setIconAppt(alarm->getMsg());
    } else {
      setIconAppt("");
    }
  }

//ui->textBrowser->verticalScrollBar()->setValue(ui->textBrowser->verticalScrollBar()->maximum());
  if (!_error.isEmpty()) {
    setIcon(1);
  }
  if (authStopped()) {
    // The list refresh above has just put the ordinary tooltip back.
    trayIcon->setToolTip(tr("Sign-in stopped: the server did not accept the login or password"));
  }

  if (startauth) {
    // After a clicked action is replayed its answer refreshes the lists, as it always did.
    if (!flushPendingActions())
      sendSearch();
  }
}

