#include "tabledelegate.h"
#include "listroles.h"
#include "theme.h"

#include <QPainter>

namespace
{
const int kPadX = 14;     // text inset from the sides of the row
const int kPadY = 9;      // ... and from its top and bottom
const int kLineGap = 3;   // between lines of a row
const int kInset = 2;     // the hover/selection plate inside the row

QFont semibold(const QFont &font)
{
  QFont f(font);
  f.setWeight(QFont::DemiBold);
  return f;
}

int lineHeight(const QFont &font)
{
  return qMax(QFontMetrics(font).height(), QFontMetrics(semibold(font)).height());
}

// One line, whatever the sender put into it (line breaks, tabs, runs of spaces).
QString oneLine(const QString &text)
{
  return text.simplified();
}

// Rounded plate under a hovered or selected row, with an accent mark for selection.
void paintPlate(QPainter *p, const QStyleOptionViewItem &option)
{
  const Theme::Colors &c = Theme::colors();
  // The view has already filled a selected row with the highlight colour; start from
  // the list background so that only the plate shows.
  p->fillRect(option.rect, c.card);
  const bool selected = option.state & QStyle::State_Selected;
  const bool hover = option.state & QStyle::State_MouseOver;
  if (!selected && !hover)
    return;
  const QRectF plate = QRectF(option.rect).adjusted(kInset, kInset, -kInset, -kInset);
  p->setPen(Qt::NoPen);
  p->setBrush(selected ? c.selection : c.hover);
  p->drawRoundedRect(plate, 5, 5);
  if (selected) {
    const QRectF mark(plate.left() + 1, plate.center().y() - 9, 3, 18);
    p->setBrush(c.accent);
    p->drawRoundedRect(mark, 1.5, 1.5);
  }
}

void drawLine(QPainter *p, const QRect &rect, const QFont &font, const QColor &color,
              const QString &text, Qt::Alignment align = Qt::AlignLeft)
{
  const QFontMetrics fm(font);
  p->setFont(font);
  p->setPen(color);
  // QPainter::drawText() takes the string as plain text.
  p->drawText(rect, align | Qt::AlignVCenter | Qt::TextSingleLine,
              fm.elidedText(oneLine(text), Qt::ElideRight, rect.width()));
}
}

void MailDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                         const QModelIndex &index) const
{
  const Theme::Colors &c = Theme::colors();
  const QFont base = option.font;
  const QFont bold = semibold(base);
  const int lh = lineHeight(base);

  const QString title = index.data(ListRole::Title).toString();
  const QString detail = index.data(ListRole::Detail).toString();
  QString subject = index.data(ListRole::Subject).toString();
  if (subject.trimmed().isEmpty())
    subject = tr("(no subject)");
  const QString body = index.data(ListRole::Body).toString();
  const QString time = index.data(ListRole::Time).toString();

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing);
  paintPlate(painter, option);

  const QRect area = option.rect.adjusted(kPadX, kPadY, -kPadX, -kPadY);

  // 1: sender ...................... time
  QRect line(area.left(), area.top(), area.width(), lh);
  const int timeWidth = QFontMetrics(base).horizontalAdvance(time);
  drawLine(painter, line, base, c.secondaryText, time, Qt::AlignRight);
  const int senderWidth = qMax(0, area.width() - timeWidth - 12);
  const QString shownTitle = QFontMetrics(bold).elidedText(oneLine(title), Qt::ElideRight, senderWidth);
  drawLine(painter, QRect(line.left(), line.top(), senderWidth, lh), bold, c.text, shownTitle);
  const int used = QFontMetrics(bold).horizontalAdvance(shownTitle) + 8;
  if (!detail.isEmpty() && senderWidth - used > 40)
    drawLine(painter, QRect(line.left() + used, line.top(), senderWidth - used, lh), base,
             c.secondaryText, detail);

  // 2: subject
  line.translate(0, lh + kLineGap);
  drawLine(painter, line, base, c.text, subject);

  // 3: start of the text
  line.translate(0, lh + kLineGap);
  drawLine(painter, line, base, c.secondaryText, body);

  painter->restore();
}

QSize MailDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
  return QSize(240, 2 * kPadY + 3 * lineHeight(option.font) + 2 * kLineGap);
}

void ReminderDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                             const QModelIndex &index) const
{
  const Theme::Colors &c = Theme::colors();
  const QFont base = option.font;
  const QFont bold = semibold(base);
  const int lh = lineHeight(base);

  const QString title = index.data(ListRole::Title).toString();
  const QString range = index.data(ListRole::Time).toString();
  const QString status = index.data(ListRole::Status).toString();
  const bool overdue = index.data(ListRole::Overdue).toBool();

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing);
  paintPlate(painter, option);

  const QRect area = option.rect.adjusted(kPadX, kPadY, -kPadX, -kPadY);

  // 1: subject ................ time range
  QRect line(area.left(), area.top(), area.width(), lh);
  const int rangeWidth = QFontMetrics(base).horizontalAdvance(range);
  drawLine(painter, line, base, c.secondaryText, range, Qt::AlignRight);
  drawLine(painter, QRect(line.left(), line.top(), qMax(0, area.width() - rangeWidth - 12), lh),
           bold, c.text, title);

  // 2: "In 15 minutes" / "Overdue by 5 minutes"
  line.translate(0, lh + kLineGap);
  drawLine(painter, line, bold, overdue ? c.error : c.success, status);

  painter->restore();
}

QSize ReminderDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
  return QSize(240, 2 * kPadY + 2 * lineHeight(option.font) + kLineGap);
}
