#include "settingsui.h"
#include "ui_zebra.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFontMetricsF>
#include <QIcon>
#include <QLayout>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QTextDocument>
#include <QtMath>

namespace
{
const char kVersion[] = "1.0.0";
const int kFilterLines = 3;     // lines of patterns each filter field shows
// What Windows adds around the window: the title bar and the thin frame of a dialog
// that cannot be resized (about 33 px at 100 %), with a little to spare.
const int kWindowFrame = 40;
const int kMinCardsHeight = 200; // however small the screen

QString aboutHtml()
{
  // Static text only. The colours come from the palette, so it reads in both schemes.
  // The copyright lines stay in their original form.
  const auto esc = [](const QString &text) { return text.toHtmlEscaped(); };
  return QStringLiteral(
           "<table cellspacing='0' cellpadding='0'><tr>"
           "<td valign='middle'><img src=':/icons/tray-ok.svg' width='52' height='52'></td>"
           "<td valign='middle' style='padding-left:14px'>"
           "<div style='font-size:15pt; font-weight:600'>%1</div>"
           "<div>%2</div></td></tr></table>"
           "<p style='margin-top:18px'>%3</p>"
           "<p>%4<br><a href='https://github.com/deepbadger/Zebra'>github.com/deepbadger/Zebra</a></p>"
           "<p>%5<br><a href='https://github.com/skylevels/ZebraCC'>github.com/skylevels/ZebraCC</a></p>"
           "<p>%6</p>"
           "<p>%7<br>%8</p>"
           "<p>&copy; 2012-2019 Dmitry Ermolenko &lt;deep1@list.ru&gt;<br>&copy; 2026 Skylevels</p>")
         .arg(esc(QCoreApplication::translate("Zebra", "Zebra")),
              esc(QCoreApplication::translate("Zebra", "Zimbra mail notifications")),
              esc(QCoreApplication::translate("Zebra", "Version %1").arg(kVersion)),
              esc(QCoreApplication::translate("Zebra", "Original program: Dmitry Ermolenko, 2012-2019")),
              esc(QCoreApplication::translate("Zebra", "Fork author: Skylevels, 2026")),
              esc(QCoreApplication::translate("Zebra", "With the help of Claude, an AI assistant by Anthropic")),
              esc(QCoreApplication::translate("Zebra", "License: %1"))
                .arg(QStringLiteral("<a href='https://www.gnu.org/licenses/old-licenses/gpl-2.0.html'>GNU GPL v2</a>")),
              esc(QCoreApplication::translate("Zebra", "Zebra is free software and comes with ABSOLUTELY NO WARRANTY.")));
}

// Room for three lines of patterns in each filter field, at any font size and scaling.
void fitFilterFields(Ui::Zebra *ui)
{
  for (QPlainTextEdit *edit : {ui->rxWhite, ui->rxBlack}) {
    edit->ensurePolished();
    // The document margin above and below the lines; QPlainTextEdit wants one pixel
    // more than that before it stops showing a scroll bar.
    const int text = qCeil(QFontMetricsF(edit->font()).lineSpacing() * kFilterLines
                           + 2 * edit->document()->documentMargin()) + 1;
    // contentsMargins(): the border and the padding the style sheet gives the field
    // (the same in focus, where the bottom border is thicker and the padding thinner).
    const QMargins frame = edit->contentsMargins();
    edit->setFixedHeight(text + frame.top() + frame.bottom());
  }
}

// Fits the window to the screen it is shown on.
class ScreenFit : public QObject
{
public:
  ScreenFit(Ui::Zebra *ui, QDialog *dialog) : QObject(dialog), m_ui(ui), m_dialog(dialog) {}

protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (watched == m_dialog && event->type() == QEvent::Show) {
      if (QScreen *screen = m_dialog->screen())
        fitSettingsToScreen(m_ui, m_dialog, screen->availableGeometry().height());
    }
    return false;
  }

private:
  Ui::Zebra *m_ui;
  QDialog *m_dialog;
};
}

void fitSettingsToScreen(Ui::Zebra *ui, QDialog *dialog, int availableHeight)
{
  dialog->ensurePolished();
  QScrollArea *area = ui->scrollArea;
  // As tall as the cards: nothing scrolls. A scroll area asks for no particular height
  // of its own, so it is always set here.
  const int natural = area->widget()->sizeHint().height();
  area->setFixedHeight(natural);
  const int rest = ui->page->layout()->sizeHint().height() - natural;   // header, buttons, margins
  const int room = availableHeight - kWindowFrame - rest;
  if (natural > room)
    area->setFixedHeight(qMax(room, kMinCardsHeight));
  // Take the new size at once, page by page up to the window, instead of over the next
  // turns of the event loop: the window may be about to appear.
  for (QWidget *level : {static_cast<QWidget *>(ui->page), static_cast<QWidget *>(ui->stackedWidget),
                         static_cast<QWidget *>(dialog)}) {
    level->layout()->invalidate();
    level->layout()->activate();
  }
}

void decorateSettingsWindow(Ui::Zebra *ui, QDialog *dialog)
{
  ui->labelLogo->setPixmap(QIcon(QStringLiteral(":/icons/tray-ok.svg"))
                           .pixmap(QSize(40, 40), dialog->devicePixelRatioF()));

  // Qt's own translations are not shipped, so the standard captions are set here.
  ui->buttonBox->button(QDialogButtonBox::Ok)->setText(QCoreApplication::translate("Zebra", "Save"));
  ui->buttonBox->button(QDialogButtonBox::Cancel)->setText(QCoreApplication::translate("Zebra", "Cancel"));

  // TLS errors and server answers are shown here: never as rich text. The status line
  // takes the place of the subtitle while it has something to say.
  ui->labelInfo->setTextFormat(Qt::PlainText);
  ui->labelInfo->hide();

  fitFilterFields(ui);

  // The cards lie on the window's own background; the scroll area adds nothing.
  ui->scrollArea->viewport()->setAutoFillBackground(false);
  ui->scrollContents->setAutoFillBackground(false);

  // One size, decided by the contents; the window cannot be stretched.
  dialog->layout()->setSizeConstraint(QLayout::SetFixedSize);
  dialog->setWindowFlag(Qt::MSWindowsFixedSizeDialogHint, true);
  if (QScreen *screen = dialog->screen())
    fitSettingsToScreen(ui, dialog, screen->availableGeometry().height());
  dialog->installEventFilter(new ScreenFit(ui, dialog));

  ui->textBrowser->setHtml(aboutHtml());
}
