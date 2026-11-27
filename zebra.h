#ifndef ZEBRA_H
#define ZEBRA_H

#define DBG

#include <QSystemTrayIcon>
#include <QDialog>

#include <QMessageBox>
#include <QList>
#include <QMap>
#include <QPair>
#include <QSettings>
#include <QSet>
#include <QSslError>
#include <QUrl>


#include <QCloseEvent>
#include <QMenu>

#include "appsettings.h"
#include <QTimer>
//#include "alarm.h"



namespace Ui
{
class Zebra;
}

class QNetworkAccessManager;
class QNetworkReply;
class AuthGuard;
class NotificationPopup;
class QPlainTextEdit;
class Alarm;
class Messages;
class inf_appt;
struct SoapReply;




class Zebra : public QDialog
{
  Q_OBJECT

public:
  explicit Zebra(QWidget *parent = nullptr);
  ~Zebra();

  void setVisible(bool visible);

public slots:
  // Another copy of the program was started in this session (see singleinstance.h).
  void anotherCopyStarted();

signals:
  void addFilter(QString);


protected:
  void closeEvent(QCloseEvent *event);


private slots:
  void timerupdate();
  void acceptOK();
  void acceptNO();
  void setIcon(int index);
  void setIconAppt(int index);
  void setIconAppt(QString str);
  void iconActivated(QSystemTrayIcon::ActivationReason reason);
  void iconActivatedAppt(QSystemTrayIcon::ActivationReason reason);
  void showMessage();
  void messageClicked();
  void changeRX();
  void showMessages(bool l);

  void sendAuth();
  void sendSearch();
  void sendDismiss(QString invId);
  void sendRead(QString invId);
  void addtoFilter(QString s);
  void replyFinished(QNetworkReply *reply);
  void replyEncrypted();
  void passwordEdited();
  void showAuthStopped();
  void sslErrors(QNetworkReply *reply, const QList<QSslError> &errors);
  void about();
  void viewMail();
  void viewMessage(const QString &id);
  void viewmessMail();
  void changeBrowser();

  void updateTrayIcon();
  void autoRun_slot();


private:
  enum RequestKind { AuthRequest = 0, SearchRequest, DismissRequest, ReadRequest, RequestKindCount };

  void setupNetwork();
  void createTrayIcon();
  void createActions();
  QUrl serviceUrl(const QString &path) const;
  bool soapSend(const QString &body, RequestKind kind, const QString &arg = QString());
  void abortRequests();
  void connectionLost(const QString &message);
  bool flushPendingActions();
  bool authStopped() const;
  void setInfo(const QString &text, const char *tone = "");
  QString checkFilterField(QPlainTextEdit *field);
  QString filterSummary() const;
  NotificationPopup *notificationPopup();
  void notify(const QString &title, const QString &text, int kind, int msecs);
  void initSettings();
  void fillAccountFields();
  QString loginFieldValue() const;
  void saveSettings();
  void storePassword(const QString &password);
  void openWebClient(const QString &query);
  void signInToWebClient();
  void runBrw(const QString &auth);
  void doxml(const SoapReply &soap, int kind, const QString &arg);


  Ui::Zebra *ui = nullptr;
  QSystemTrayIcon *trayIcon = nullptr;
  QSystemTrayIcon *trayIconAppt = nullptr;
  QMenu *trayIconMenu = nullptr;
  QTimer *timer = nullptr;
  QTimer *timerIcon = nullptr;
  int IconN;



  QAction *minimizeAction = nullptr;
  QAction *maximizeAction = nullptr;
  QAction *restoreAction = nullptr;
  QAction *quitAction = nullptr;
  QAction *viewAction = nullptr;
  QAction *messviewAction = nullptr;

  QNetworkAccessManager *nam = nullptr;
  int _generation = 0;                       // bumped when the account settings change
  int _inFlight[RequestKindCount] = {0, 0, 0, 0};
  QList<QPair<int, QString> > _pendingActions; // "mark read"/"dismiss" waiting for a new login
  QString _authToken;
  QString _sessionID;
  QString _changeToken;
  QString _error;
  int _error_cnt = 0;
  int _reauth_cnt = 0;
  NotificationPopup *popup = nullptr;      // the program's own notifications
  bool _filterErrorShown = false;            // the status line shows a broken filter
  AuthGuard *authGuard = nullptr;            // counts rejected sign-ins, kept in the registry
  bool _passwordEdited = false;              // the password field was typed in since OK/Cancel
  int _msgget;
  int _prevIcon;

  QMap <QString, QString> settings;
  QSettings configs;
  AppSettings::InstallDefaults _installDefaults;   // the server and domain set for this PC
  //QSettings *autorun;
  QMap <QString, QString> messages;
  Alarm *alarm = nullptr;
  Messages *mess = nullptr;
  int ord = 0;
};

#endif // ZEBRA_H
