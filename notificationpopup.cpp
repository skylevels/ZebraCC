#include "notificationpopup.h"
#include "elidedlabel.h"
#include "theme.h"

#include <QCoreApplication>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QScreen>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
const int kShadow = 16;     // transparent margin around the card, room for its shadow
const int kCardWidth = 360;
const int kMaxLines = 7;    // of a text notice (server errors can be long)
const int kMaxChars = 600;
const int kMaxMailRows = 5; // messages listed in the new-mail notice; more are counted

QString iconFor(NotificationPopup::Kind kind)
{
  switch (kind) {
    case NotificationPopup::Mail:
      return QStringLiteral(":/icons/tray-mail.svg");
    case NotificationPopup::Warning:
    case NotificationPopup::Error:
      return QStringLiteral(":/icons/tray-error.svg");
    default:
      return QStringLiteral(":/icons/tray-ok.svg");
  }
}

QString clip(const QString &text)
{
  QStringList lines = text.trimmed().split(QLatin1Char('\n'));
  bool cut = false;
  if (lines.size() > kMaxLines) {
    lines = lines.mid(0, kMaxLines);
    cut = true;
  }
  QString t = lines.join(QLatin1Char('\n'));
  if (t.size() > kMaxChars) {
    t = t.left(kMaxChars);
    cut = true;
  }
  if (cut)
    t += QStringLiteral(" ...");
  return t;
}

// A thin cross in the given colour, sharp at any display scaling.
QIcon crossIcon(const QColor &color, qreal dpr)
{
  const int size = 12;
  QPixmap pm(QSize(size, size) * dpr);
  pm.setDevicePixelRatio(dpr);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(color, 1.3, Qt::SolidLine, Qt::RoundCap));
  p.drawLine(QPointF(2.5, 2.5), QPointF(9.5, 9.5));
  p.drawLine(QPointF(9.5, 2.5), QPointF(2.5, 9.5));
  return QIcon(pm);
}

// One message of the new-mail notice: the sender in bold with the time on the right,
// the subject under it. Each line is cut with "..." rather than wrapped, so every
// message takes the same two lines and the list reads at a glance.
QWidget *mailRow(const NotificationPopup::MailLine &line, QWidget *parent)
{
  QWidget *row = new QWidget(parent);
  ElidedLabel *sender = new ElidedLabel(row);
  sender->setText(line.sender.simplified());
  sender->setProperty("role", "popupSender");
  QLabel *time = new QLabel(row);
  time->setTextFormat(Qt::PlainText);
  time->setText(line.time);
  time->setProperty("role", "secondary");
  ElidedLabel *subject = new ElidedLabel(row);
  const QString text = line.subject.simplified();
  subject->setText(text.isEmpty() ? QCoreApplication::translate("NotificationPopup", "(no subject)") : text);

  QHBoxLayout *top = new QHBoxLayout;
  top->setSpacing(12);
  top->addWidget(sender, 1);
  top->addWidget(time);
  QVBoxLayout *lines = new QVBoxLayout(row);
  lines->setContentsMargins(0, 0, 0, 0);
  lines->setSpacing(2);
  lines->addLayout(top);
  lines->addWidget(subject);
  return row;
}
}

NotificationPopup::NotificationPopup(QWidget *parent)
  : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
            | Qt::WindowDoesNotAcceptFocus | Qt::NoDropShadowWindowHint)
{
  setObjectName(QStringLiteral("NotificationPopup"));
  setAttribute(Qt::WA_TranslucentBackground);
  setAttribute(Qt::WA_ShowWithoutActivating);
  setFocusPolicy(Qt::NoFocus);

  // The visible part: a card with a soft shadow inside the transparent margin.
  QFrame *card = new QFrame(this);
  m_card = card;
  card->setObjectName(QStringLiteral("popupCard"));
  QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(card);
  shadow->setBlurRadius(kShadow * 1.5);
  shadow->setOffset(0, 3);
  shadow->setColor(QColor(0, 0, 0, 70));
  card->setGraphicsEffect(shadow);

  m_icon = new QLabel(card);
  m_icon->setFixedSize(18, 18);
  m_app = new QLabel(QCoreApplication::translate("Zebra", "Zebra"), card);
  m_app->setProperty("role", "secondary");
  m_close = new QToolButton(card);
  m_close->setObjectName(QStringLiteral("popupClose"));
  m_close->setToolTip(tr("Close"));
  m_close->setFocusPolicy(Qt::NoFocus);
  m_close->setIconSize(QSize(12, 12));
  m_title = new QLabel(card);
  m_title->setProperty("role", "popupTitle");
  m_text = new QLabel(card);
  for (QLabel *label : {m_app, m_title, m_text})
    label->setTextFormat(Qt::PlainText);   // senders and subjects come from outside
  m_title->setWordWrap(true);
  m_text->setWordWrap(true);
  m_mail = new QWidget(card);
  QVBoxLayout *mailList = new QVBoxLayout(m_mail);
  mailList->setContentsMargins(0, 4, 0, 0);
  mailList->setSpacing(10);
  m_mail->hide();

  QHBoxLayout *head = new QHBoxLayout;
  head->setSpacing(8);
  head->addWidget(m_icon);
  head->addWidget(m_app);
  head->addStretch();
  head->addWidget(m_close);

  QVBoxLayout *inner = new QVBoxLayout(card);
  inner->setContentsMargins(16, 10, 10, 16);
  inner->setSpacing(4);
  inner->addLayout(head);
  inner->addSpacing(4);
  inner->addWidget(m_title);
  inner->addWidget(m_text);
  inner->addWidget(m_mail);

  QVBoxLayout *outer = new QVBoxLayout(this);
  outer->setContentsMargins(kShadow, kShadow, kShadow, kShadow);
  outer->addWidget(card);
  setFixedWidth(kCardWidth + 2 * kShadow);

  connect(m_close, &QToolButton::clicked, this, &NotificationPopup::fadeOut);
  m_timer.setSingleShot(true);
  connect(&m_timer, &QTimer::timeout, this, &NotificationPopup::fadeOut);

  m_fade = new QPropertyAnimation(this, "windowOpacity", this);
  connect(m_fade, &QPropertyAnimation::finished, this, [this]() {
    if (m_closing) {
      m_closing = false;
      hide();
      emit closed();
    }
  });
}

void NotificationPopup::showNotice(const QString &title, const QString &text, Kind kind, int msecs,
                                   const QRect &anchor)
{
  m_text->setText(clip(text));
  m_text->setVisible(!m_text->text().isEmpty());
  m_mail->hide();
  present(kind, title, msecs, anchor);
}

void NotificationPopup::showMail(const QString &title, const QList<MailLine> &mail, int msecs,
                                 const QRect &anchor)
{
  // A handful of rows: they are simply made anew each time. The list is hidden
  // meanwhile, so that showing it shows the new rows at once and the height below
  // counts them (children added to a visible widget appear only later).
  m_mail->hide();
  qDeleteAll(m_mail->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
  const int count = int(mail.size());
  // Five fit; of a longer list four are shown and a line counts the rest.
  const int shown = count <= kMaxMailRows ? count : kMaxMailRows - 1;
  for (int i = 0; i < shown; ++i)
    m_mail->layout()->addWidget(mailRow(mail.at(i), m_mail));
  if (count > shown) {
    QLabel *more = new QLabel(tr("and %n more", nullptr, count - shown), m_mail);
    more->setTextFormat(Qt::PlainText);
    more->setProperty("role", "secondary");
    m_mail->layout()->addWidget(more);
  }
  m_text->hide();
  m_mail->setVisible(count > 0);
  present(Mail, title, msecs, anchor);
}

void NotificationPopup::present(Kind kind, const QString &title, int msecs, const QRect &anchor)
{
  m_kind = kind;
  const qreal dpr = devicePixelRatioF();
  m_icon->setPixmap(QIcon(iconFor(kind)).pixmap(QSize(18, 18), dpr));
  m_close->setIcon(crossIcon(Theme::colors().secondaryText, dpr));
  m_title->setText(title.trimmed());
  m_title->setVisible(!m_title->text().isEmpty());
  Theme::setTone(m_title, kind == Error || kind == Warning ? "error" : "");

  // The height follows the text for the fixed width. The layouts keep the sizes of the
  // previous text until the next event loop pass; drop them first.
  m_card->layout()->invalidate();
  m_card->updateGeometry();
  layout()->invalidate();
  const int h = layout()->totalHeightForWidth(width());
  setFixedHeight(h > 0 ? h : layout()->totalSizeHint().height());
  place(anchor);

  m_closing = false;
  m_fade->stop();
  if (!isVisible()) {
    setWindowOpacity(0.0);
    show();
  }
  raise();
  m_fade->setDuration(160);
  m_fade->setStartValue(windowOpacity());
  m_fade->setEndValue(1.0);
  m_fade->start();
  m_timer.start(qMax(3000, msecs));
}

void NotificationPopup::place(const QRect &anchor)
{
  QScreen *screen = anchor.isValid() ? QGuiApplication::screenAt(anchor.center()) : nullptr;
  if (!screen)
    screen = QGuiApplication::primaryScreen();
  if (!screen)
    return;
  // Next to the notification area: the corner of the work area nearest to the tray icon.
  // The transparent margin keeps the card itself a little off the screen edges.
  const QRect area = screen->availableGeometry();
  const QPoint ref = anchor.isValid() ? anchor.center() : area.bottomRight();
  const int x = ref.x() >= area.center().x() ? area.right() - width() + 1 - 4 : area.left() + 4;
  const int y = ref.y() >= area.center().y() ? area.bottom() - height() + 1 - 4 : area.top() + 4;
  move(x, y);
}

void NotificationPopup::fadeOut()
{
  if (!isVisible() || m_closing)
    return;
  m_timer.stop();
  m_closing = true;
  m_fade->stop();
  m_fade->setDuration(200);
  m_fade->setStartValue(windowOpacity());
  m_fade->setEndValue(0.0);
  m_fade->start();
}

void NotificationPopup::paintEvent(QPaintEvent *)
{
  // Everything visible is the card (style sheet) and its shadow; the rest stays clear.
}

void NotificationPopup::mousePressEvent(QMouseEvent *event)
{
  event->accept();
}

void NotificationPopup::mouseReleaseEvent(QMouseEvent *event)
{
  if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
    emit clicked();
    fadeOut();
  }
}

void NotificationPopup::enterEvent(QEnterEvent *)
{
  // Do not close under the mouse: the user is reading it.
  m_timer.stop();
}

void NotificationPopup::leaveEvent(QEvent *)
{
  if (isVisible() && !m_closing)
    m_timer.start(3000);
}
