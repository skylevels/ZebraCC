#ifndef NOTIFICATIONPOPUP_H
#define NOTIFICATIONPOPUP_H

#include <QTimer>
#include <QWidget>

class QLabel;
class QPropertyAnimation;
class QToolButton;

// The program's own notification, drawn in the theme of the program, shown next to the
// notification area. It replaces the Windows balloon: when Windows notifications are
// turned off (as they are on some managed machines) Windows falls back to the old
// yellow balloon tips.
//
// It never takes the keyboard focus, closes by itself after a while (not while the
// mouse is over it), on a click, or with its close button. All texts are plain text:
// the new-mail notice shows senders and subjects as they came.
class NotificationPopup : public QWidget
{
  Q_OBJECT
public:
  enum Kind { Info, Mail, Warning, Error };

  // One message in the new-mail notice.
  struct MailLine {
    QString sender;    // the name, or the address when there is no name
    QString subject;
    QString time;      // as the mail list shows it
  };

  explicit NotificationPopup(QWidget *parent = nullptr);

  // Shows the notice, or replaces the one on screen. anchor is the tray icon's place
  // on the screen (QSystemTrayIcon::geometry()); without it, the bottom right corner
  // of the primary screen is used.
  void showNotice(const QString &title, const QString &text, Kind kind, int msecs,
                  const QRect &anchor = QRect());

  // The new-mail notice: a sender line and a subject line per message, the newest
  // first. The first few messages are listed, the rest only counted.
  void showMail(const QString &title, const QList<MailLine> &mail, int msecs,
                const QRect &anchor = QRect());

signals:
  void clicked();   // the notice itself was clicked (not its close button)
  void closed();    // it has faded out

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void enterEvent(QEnterEvent *event) override;
  void leaveEvent(QEvent *event) override;

private:
  void present(Kind kind, const QString &title, int msecs, const QRect &anchor);
  void place(const QRect &anchor);
  void fadeOut();

  Kind m_kind = Info;
  QLabel *m_icon;
  QLabel *m_app;
  QLabel *m_title;
  QLabel *m_text;
  QWidget *m_mail;     // the message list of the new-mail notice
  QToolButton *m_close;
  QWidget *m_card;
  QTimer m_timer;
  QPropertyAnimation *m_fade;
  bool m_closing = false;
};

#endif // NOTIFICATIONPOPUP_H
