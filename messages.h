#ifndef MESSAGES_H
#define MESSAGES_H

#include <QWidget>
#include <QItemSelection>
#include "inf.h"
#include "notificationpopup.h"

namespace Ui
{
class Messages;
}

class inf_mail;
class Messmodel;
class QStyledItemDelegate;

class Messages : public QWidget
{
  Q_OBJECT

public:
  explicit Messages(QWidget *parent = 0);
  ~Messages();

  mresult check(const QList<inf_mail> list);
  // What the new-mail notice lists: every message of the list, the newest first.
  QList<NotificationPopup::MailLine> summary() const;
  int cnt();


signals:
  void emul(QString);
  void filter(QString);
  void open();                  // the mailbox in the browser
  void openMessage(QString id); // one message in the browser

private slots:
  void slotLoadTransaction(const QItemSelection & sel, const QItemSelection & desel);
  void acceptRead();
  void acceptOpen();
  void acceptFilter();
  void filterOK(QString s);

private:
  QString chosenMessage() const;

  Ui::Messages *ui;
  Messmodel *Model;
  QStyledItemDelegate *delegat;
};

#endif // MESSAGES_H
