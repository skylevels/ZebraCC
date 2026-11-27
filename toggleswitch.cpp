#include "toggleswitch.h"
#include "theme.h"

#include <QPainter>
#include <QStyleOptionButton>

namespace
{
const int kMargin = 3;     // room for the keyboard focus ring
const int kTrackW = 40;
const int kTrackH = 20;
const int kGap = 12;       // between the switch and its text

// The text as it is shown: "&&" is a literal ampersand, a single "&" marks the mnemonic.
QString visibleText(const QString &text)
{
  QString t = text;
  t.replace(QLatin1String("&&"), QString(QChar(0x1)));
  t.remove(QLatin1Char('&'));
  t.replace(QChar(0x1), QLatin1Char('&'));
  return t;
}
}

ToggleSwitch::ToggleSwitch(QWidget *parent) : QCheckBox(parent)
{
  setAttribute(Qt::WA_Hover);
}

ToggleSwitch::ToggleSwitch(const QString &text, QWidget *parent) : QCheckBox(text, parent)
{
  setAttribute(Qt::WA_Hover);
}

QSize ToggleSwitch::sizeHint() const
{
  const QFontMetrics fm(font());
  const QString t = visibleText(text());
  const int textWidth = t.isEmpty() ? 0 : kGap + fm.horizontalAdvance(t) + 2;
  return QSize(kMargin + kTrackW + textWidth + kMargin, qMax(kTrackH, fm.height()) + 2 * kMargin + 2);
}

QSize ToggleSwitch::minimumSizeHint() const
{
  return sizeHint();
}

bool ToggleSwitch::hitButton(const QPoint &pos) const
{
  // The text is part of the switch, as in Windows settings.
  return rect().contains(pos);
}

void ToggleSwitch::paintEvent(QPaintEvent *)
{
  const Theme::Colors &c = Theme::colors();
  QStyleOptionButton opt;
  initStyleOption(&opt);
  const bool on = isChecked();
  const bool enabled = isEnabled();
  const bool hover = enabled && (opt.state & QStyle::State_MouseOver);
  const bool pressed = enabled && isDown();

  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);

  const QRectF track(kMargin + 0.5, (height() - kTrackH) / 2.0 + 0.5, kTrackW - 1, kTrackH - 1);
  const qreal radius = track.height() / 2;

  QColor fill = Qt::transparent;
  QColor border = c.secondaryText;
  QColor knob = c.secondaryText;
  if (!enabled) {
    border = c.disabledText;
    knob = on ? c.card : c.disabledText;
    if (on)
      fill = c.disabledText;
  } else if (on) {
    fill = pressed ? c.accentPressed : (hover ? c.accentHover : c.accent);
    border = fill;
    knob = c.accentText;
  } else if (hover) {
    fill = c.hover;
  }

  p.setPen(QPen(border, 1));
  p.setBrush(fill);
  p.drawRoundedRect(track, radius, radius);

  // The knob grows a little under the mouse and when pressed, as in Windows 11.
  const qreal d = pressed ? 14 : (hover ? 12 : 10);
  const qreal cx = on ? track.right() - radius : track.left() + radius;
  p.setPen(Qt::NoPen);
  p.setBrush(knob);
  p.drawEllipse(QPointF(cx, track.center().y()), d / 2, d / 2);

  if ((opt.state & QStyle::State_HasFocus) && (opt.state & QStyle::State_KeyboardFocusChange)) {
    p.setPen(QPen(c.text, 1.5));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(track.adjusted(-3, -3, 3, 3), radius + 3, radius + 3);
  }

  if (!text().isEmpty()) {
    p.setPen(enabled ? c.text : c.disabledText);
    const QRect textRect(kMargin + kTrackW + kGap, 0, width() - kMargin - kTrackW - kGap, height());
    p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic, text());
  }
}
