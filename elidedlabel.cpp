#include "elidedlabel.h"

#include <QPainter>

ElidedLabel::ElidedLabel(QWidget *parent) : QLabel(parent)
{
  setTextFormat(Qt::PlainText);
  setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
}

QSize ElidedLabel::sizeHint() const
{
  const QMargins m = contentsMargins();
  return QSize(40, fontMetrics().height() + m.top() + m.bottom());
}

QSize ElidedLabel::minimumSizeHint() const
{
  return sizeHint();
}

void ElidedLabel::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  // The colour set by the style sheet for this label (e.g. the error tone).
  p.setPen(palette().color(foregroundRole()));
  p.setFont(font());
  const QRect r = contentsRect();
  const QString shown = fontMetrics().elidedText(text().simplified(), Qt::ElideRight, r.width());
  p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, shown);
}
