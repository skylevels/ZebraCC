// Draws every window of the program into PNG files, in the light and in the dark
// scheme, with sample data - including a message whose sender and subject are full of
// markup, which has to show up as plain text - so the design can be checked without a
// mail server and without touching the registry or the network:
//
//     screens.exe <output folder>
#include "../alarm.h"
#include "../inf.h"
#include "../messages.h"
#include "../notificationpopup.h"
#include "../settingsui.h"
#include "../theme.h"
#include "ui_zebra.h"

#include <QApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QIcon>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QTableView>
#include <QTextStream>
#include <QTranslator>

namespace
{
QTextStream out(stdout);

qint64 now()
{
  return QDateTime::currentMSecsSinceEpoch();
}

const qint64 kMinute = 60 * 1000;

QList<inf_mail> sampleMail()
{
  QList<inf_mail> list;
  auto add = [&list](const QString &id, const QString &name, const QString &from, const QString &subject,
                     const QString &fragment, qint64 ageMinutes) {
    inf_mail m;
    m.setId(id);
    m.setmid(id.mid(1));
    m.setname(name);
    m.setfrom(from);
    m.setsubject(subject);
    m.setfragment(fragment);
    m.setdate(QString::number(now() - ageMinutes * kMinute));
    list.append(m);
  };
  add("-101", QString::fromUtf8("Иван Петров"), "ivanov@example.ru",
      QString::fromUtf8("Отчёт за III квартал и планы на декабрь"),
      QString::fromUtf8("Коллеги, добрый день! Во вложении отчёт за квартал. Прошу посмотреть до пятницы "
                        "и прислать замечания, чтобы успеть до совещания."), 20);
  add("-102", QString::fromUtf8("Служба поддержки"), "support@example.ru",
      QString::fromUtf8("Заявка 4521: доступ к VPN восстановлен"),
      QString::fromUtf8("Здравствуйте! Доступ восстановлен, проверьте, пожалуйста, подключение."), 190);
  add("-103", "<h1>Big</h1> Mallory", "mallory@example.com",
      "<img src=\"file:///C:/Windows/web.png\"> <b>bold?</b> <font color=red>RED</font> %2 & done",
      "<table border=1><tr><td>cell</td></tr></table> <a href=\"http://example.com\">link</a>", 2 * 24 * 60);
  add("-104", QString(), "noreply@zimbra.example.ru", QString(),
      QString::fromUtf8("Еженедельная сводка по почтовому ящику"), 5 * 24 * 60);
  return list;
}

QList<inf_appt> sampleReminders()
{
  QList<inf_appt> list;
  auto add = [&list](const QString &id, const QString &name, qint64 startInMinutes, qint64 minutes) {
    inf_appt a;
    a.setmId(id);
    a.setmname(name);
    a.setmloc(QString::fromUtf8("Переговорная 2"));
    a.setmdur(QString::number(minutes * kMinute));
    a.setmalarmInstStart(QString::number(now() + startInMinutes * kMinute));
    a.setmnextAlarm(QString::number(now() - kMinute));
    list.append(a);
  };
  add("201", QString::fromUtf8("Планёрка отдела"), 15, 60);
  add("202", QString::fromUtf8("Звонок с подрядчиком"), -10, 30);
  add("203", QString::fromUtf8("Ревью проекта <b>Zebra</b>"), 2 * 24 * 60 + 30, 90);
  return list;
}

// Stands in for the Zebra window: the mail list window connects its buttons to these
// slots of its parent by name.
class OpenProbe : public QWidget
{
  Q_OBJECT
public:
  QStringList opened;
public slots:
  void viewMessage(const QString &id) { opened << "message " + id; }
  void viewMail() { opened << "mailbox"; }
  void sendRead(QString) {}
  void addtoFilter(QString) {}
};

// "Open" and a double click in the mail list window: which message would open.
void checkOpen()
{
  OpenProbe probe;
  Messages mail(&probe);
  mail.check(sampleMail());
  QTableView *table = mail.findChild<QTableView *>("tableView");
  mail.setAttribute(Qt::WA_DontShowOnScreen);
  mail.show();
  QApplication::processEvents();
  table->selectRow(1);
  QMetaObject::invokeMethod(&mail, "acceptOpen");
  table->clearSelection();
  QMetaObject::invokeMethod(&mail, "acceptOpen");                    // none chosen, four in the list
  QMetaObject::invokeMethod(table, "doubleClicked", Q_ARG(QModelIndex, table->model()->index(2, 1)));
  table->selectAll();
  QMetaObject::invokeMethod(&mail, "acceptOpen");                    // several chosen
  out << "open: " << probe.opened.join(", ") << "\n";
  mail.hide();
}

void shoot(QWidget *w, const QDir &dir, const QString &name);

// The login field holding just "@domain" (the default domain of the PC): the cursor goes
// in front of the domain when the window opens and when the field is entered with Tab.
void checkLoginField(const QDir &dir)
{
  QDialog settings;
  Ui::Zebra ui;
  ui.setupUi(&settings);
  decorateSettingsWindow(&ui, &settings);
  ui.lineSrv->setText("mail.example.ru");
  ui.lineLgn->setText("@example.ru");
  settings.setAttribute(Qt::WA_DontShowOnScreen);
  settings.show();
  QApplication::processEvents();
  const bool opened = settings.focusWidget() == ui.lineLgn && ui.lineLgn->cursorPosition() == 0
                      && !ui.lineLgn->hasSelectedText();
  // What Tab does to a line edit (the window is not active here, so it is sent directly).
  auto tabInto = [&ui] {
    ui.lineLgn->setCursorPosition(ui.lineLgn->text().size());
    QFocusEvent tab(QEvent::FocusIn, Qt::TabFocusReason);
    QCoreApplication::sendEvent(ui.lineLgn, &tab);
    QApplication::processEvents();
  };
  tabInto();
  const bool tabbed = ui.lineLgn->cursorPosition() == 0 && !ui.lineLgn->hasSelectedText();
  // With a user name typed in, the field behaves as any other: Tab selects it all.
  ui.lineLgn->setText("ivanov@example.ru");
  tabInto();
  const bool usual = ui.lineLgn->selectedText() == "ivanov@example.ru";
  out << "login field with \"@example.ru\": " << (opened ? "cursor in front on opening" : "NOT IN FRONT ON OPENING")
      << ", " << (tabbed ? "in front after Tab" : "NOT IN FRONT AFTER TAB") << "; with a user name "
      << (usual ? "Tab selects all as usual" : "TAB DOES NOT SELECT ALL") << "\n";
  // How a new user sees the window when the installer was given /server and /domain.
  ui.lineLgn->setText("@example.ru");
  shoot(&settings, dir, "settings-defaults.png");
  settings.hide();
}

void shoot(QWidget *w, const QDir &dir, const QString &name)
{
  w->setAttribute(Qt::WA_DontShowOnScreen);
  w->show();
  QApplication::processEvents();
  const QPixmap shot = w->grab();
  out << name << ": " << (shot.save(dir.filePath(name)) ? "saved " : "FAILED ")
      << shot.width() << "x" << shot.height() << "\n";
}

void trayIconSheet(const QDir &dir)
{
  const QStringList icons = {"tray-offline", "tray-error", "tray-ok", "tray-mail", "tray-reminder"};
  const QList<int> sizes = {16, 20, 24, 32};
  const QList<QColor> backgrounds = {QColor(0xEE, 0xEE, 0xEE), QColor(0x1F, 0x1F, 0x1F)};
  const int cell = 40;
  QImage sheet(cell * sizes.size() * backgrounds.size(), cell * icons.size(), QImage::Format_ARGB32);
  sheet.fill(Qt::white);
  QPainter p(&sheet);
  for (int b = 0; b < backgrounds.size(); ++b) {
    p.fillRect(b * cell * sizes.size(), 0, cell * sizes.size(), sheet.height(), backgrounds.at(b));
    for (int i = 0; i < icons.size(); ++i) {
      const QIcon icon(":/icons/" + icons.at(i) + ".svg");
      for (int s = 0; s < sizes.size(); ++s) {
        const int size = sizes.at(s);
        const QPixmap pm = icon.pixmap(size, size);
        const int x = (b * sizes.size() + s) * cell + (cell - size) / 2;
        p.drawPixmap(x, i * cell + (cell - size) / 2, pm);
      }
    }
  }
  p.end();
  const QImage big = sheet.scaled(sheet.size() * 2, Qt::IgnoreAspectRatio, Qt::FastTransformation);
  out << "tray-icons.png: " << (big.save(dir.filePath("tray-icons.png")) ? "saved" : "FAILED") << "\n";
}
}

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  if (argc < 2) {
    out << "usage: screens <output folder>\n";
    return 1;
  }
  const QDir dir(QString::fromLocal8Bit(argv[1]));

  QTranslator translator;
  if (translator.load("zebra_ru_RU", ":/lang"))
    app.installTranslator(&translator);

  for (const bool dark : {false, true}) {
    Theme::apply(app, dark ? Theme::Scheme::Dark : Theme::Scheme::Light);
    const QString scheme = dark ? "dark" : "light";

    // Settings, as after a successful connection.
    QDialog settings;
    Ui::Zebra ui;
    ui.setupUi(&settings);
    decorateSettingsWindow(&ui, &settings);
    ui.lineSrv->setText("mail.example.ru");
    ui.lineLgn->setText("ivanov@example.ru");
    ui.linePwd->setText("not-a-real-password");
    ui.spinBox->setValue(60);
    ui.checkBox_2->setChecked(true);
    ui.autoRun->setChecked(true);
    ui.rxWhite->setPlainText("@example.ru");
    ui.rxBlack->setPlainText("noreply@|news@|digest@|notifications@|mailer-daemon@\n@spam.example.com");
    Theme::setFieldState(ui.lineSrv, "ok");
    Theme::setFieldState(ui.rxWhite, "ok");
    Theme::setFieldState(ui.rxBlack, "ok");
    auto status = [&ui](const QString &text, const char *tone) {   // as Zebra::setInfo()
      ui.labelInfo->setText(text);
      ui.labelInfo->setVisible(!text.isEmpty());
      ui.labelSubtitle->setVisible(text.isEmpty());
      Theme::setTone(ui.labelInfo, tone);
    };
    status(QCoreApplication::translate("Zebra", "Connected over %1 (%2)")
           .arg("TLSv1.2", "ECDHE-ECDSA-AES128-GCM-SHA256"), "");
    shoot(&settings, dir, "settings-" + scheme + ".png");
    const QSize normalSize = settings.size();

    // Each filter field shows three lines; with a fourth it scrolls.
    const QString white = ui.rxWhite->toPlainText();
    auto linesFit = [&ui](int lines) {
      QStringList text;
      for (int i = 1; i <= lines; ++i)
        text << QString("sender%1@example.ru").arg(i);
      ui.rxWhite->setPlainText(text.join('\n'));
      QApplication::processEvents();
      return ui.rxWhite->verticalScrollBar()->maximum() == 0;
    };
    const bool three = linesFit(3);
    const bool four = linesFit(4);
    out << "filter fields " << ui.rxWhite->height() << " and " << ui.rxBlack->height() << " px high: 3 lines "
        << (three ? "fit" : "DO NOT FIT") << ", 4 lines " << (four ? "fit too" : "scroll") << "\n";
    ui.rxWhite->setPlainText(white);

    // A small work area (1920x1080 at 150 % scaling: 720 - 40 for the taskbar): the
    // cards scroll and the buttons stay on the screen.
    fitSettingsToScreen(&ui, &settings, 680);
    shoot(&settings, dir, "settings-small-" + scheme + ".png");
    out << "on a 680 px work area: window " << settings.height() << " px + frame, cards scroll by "
        << ui.scrollArea->verticalScrollBar()->maximum() << " px"
        << (settings.height() + 40 <= 680 ? "" : " (DOES NOT FIT)") << "\n";
    ui.scrollArea->verticalScrollBar()->setValue(ui.scrollArea->verticalScrollBar()->maximum());
    shoot(&settings, dir, "settings-small-end-" + scheme + ".png");
    fitSettingsToScreen(&ui, &settings, 4000);
    QApplication::processEvents();

    // The same window when the sign-in has been stopped, with a broken black list and a
    // long status text: the size must not change.
    Theme::setFieldState(ui.lineSrv, "");
    ui.rxBlack->setPlainText("noreply@|(news");
    Theme::setFieldState(ui.rxBlack, "error");
    status(QCoreApplication::translate("Zebra", "Sign-in stopped: the server did not accept the login or password"),
           "error");
    shoot(&settings, dir, "settings-stopped-" + scheme + ".png");
    status(QCoreApplication::translate("Zebra", "Black list: %1").arg("missing closing parenthesis, "
           "unexpected end of the regular expression, and some more words to make it long"), "error");
    QApplication::processEvents();
    out << "settings size " << normalSize.width() << "x" << normalSize.height() << ", with a long status "
        << settings.width() << "x" << settings.height()
        << (settings.size() == normalSize ? " (unchanged)" : " (CHANGED)") << ", resizable: "
        << (settings.minimumSize() == settings.maximumSize() ? "no" : "YES") << "\n";

    ui.stackedWidget->setCurrentIndex(1);
    shoot(&settings, dir, "about-" + scheme + ".png");
    settings.hide();

    Messages mail(nullptr);
    mail.check(sampleMail());
    QMetaObject::invokeMethod(&mail, "filterOK", Q_ARG(QString, QCoreApplication::translate("Zebra", "white list %1")
                              .arg("@example.ru") + "; " + QCoreApplication::translate("Zebra", "black list %1")
                              .arg("noreply@|news@")));
    mail.findChild<QTableView *>("tableView")->selectRow(1);
    shoot(&mail, dir, "mail-" + scheme + ".png");
    mail.hide();

    Alarm reminders(nullptr);
    reminders.checkAppt(sampleReminders());
    reminders.findChild<QTableView *>("tableView")->selectRow(2);
    shoot(&reminders, dir, "reminders-" + scheme + ".png");
    reminders.hide();

    QMenu menu;
    QAction *view = menu.addAction(QCoreApplication::translate("Zebra", "Open in &browser"));
    menu.addAction(QCoreApplication::translate("Zebra", "&View mail"));
    menu.addAction(QCoreApplication::translate("Zebra", "&Hide"))->setEnabled(false);
    menu.addAction(QCoreApplication::translate("Zebra", "&Settings"));
    menu.addSeparator();
    menu.addAction(QCoreApplication::translate("Zebra", "&Quit"));
    menu.setDefaultAction(view);
    shoot(&menu, dir, "menu-" + scheme + ".png");
    menu.hide();

    // The program's own notifications.
    NotificationPopup popup;
    popup.showNotice(QCoreApplication::translate("Zebra", "Zebra is already running"),
                     QCoreApplication::translate("Zebra", "Its icon is in the notification area next to the clock."),
                     NotificationPopup::Info, 8000);
    shoot(&popup, dir, "notice-second-copy-" + scheme + ".png");
    // The new-mail notice from the list of the mail window, as Zebra::doxml() makes it.
    const QList<NotificationPopup::MailLine> mailLines = mail.summary();
    popup.showMail(QCoreApplication::translate("Zebra", "%n new message(s)", nullptr, int(mailLines.size())),
                   mailLines, 10000);
    shoot(&popup, dir, "notice-mail-" + scheme + ".png");
    QList<NotificationPopup::MailLine> many = mailLines;
    for (int i = 1; i <= 4; ++i)
      many.append({QString::fromUtf8("Рассылка новостей %1").arg(i), QString::fromUtf8("Новости недели"),
                   QString("08:%1").arg(10 * i)});
    popup.showMail(QCoreApplication::translate("Zebra", "%n new message(s)", nullptr, int(many.size())), many, 10000);
    shoot(&popup, dir, "notice-mail-many-" + scheme + ".png");
    popup.showNotice(QCoreApplication::translate("Zebra", "Sign-in stopped"),
                     QCoreApplication::translate("Zebra", "The server did not accept the login or password. After %1 "
                     "failed attempts in a row Zebra has stopped signing in, so that the account does not get "
                     "locked. Check the login and enter the password again in Settings: mail checking will "
                     "resume.").arg(3), NotificationPopup::Warning, 30000);
    shoot(&popup, dir, "notice-stopped-" + scheme + ".png");
    popup.hide();
  }

  checkOpen();
  checkLoginField(dir);
  trayIconSheet(dir);
  out.flush();
  return 0;
}

#include "screens.moc"
