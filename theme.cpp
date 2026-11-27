#include "theme.h"

#include <QApplication>
#include <QGuiApplication>
#include <QList>
#include <QPair>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QVariant>
#include <QWidget>

namespace Theme
{
namespace
{
Scheme g_requested = Scheme::System;
Colors g_colors;
QColor g_systemAccent;
bool g_hooked = false;

QColor mix(const QColor &a, const QColor &b, qreal t)
{
  return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                          a.greenF() + (b.greenF() - a.greenF()) * t,
                          a.blueF() + (b.blueF() - a.blueF()) * t);
}

QColor withLightness(const QColor &c, qreal lightness)
{
  float h = 0, s = 0, l = 0, a = 1;
  c.getHslF(&h, &s, &l, &a);
  return QColor::fromHslF(h < 0 ? 0 : h, s, qBound<qreal>(0.0, lightness, 1.0), a);
}

// The Windows accent colour, made readable: dark enough for white text in the light
// scheme, light enough to stand out on dark grey in the dark one.
QColor accentFor(bool dark)
{
  QColor a = g_systemAccent;
  if (!a.isValid() || a.hslSaturationF() < 0.2)
    a = QColor(0x00, 0x67, 0xC0);   // Windows 11 default blue
  const qreal l = a.lightnessF();
  return dark ? withLightness(a, qMax<qreal>(l, 0.70)) : withLightness(a, qMin<qreal>(l, 0.40));
}

Colors build(bool dark)
{
  Colors c;
  c.dark = dark;
  c.accent = accentFor(dark);
  if (!dark) {
    c.window = QColor(0xF3, 0xF3, 0xF3);
    c.card = QColor(0xFF, 0xFF, 0xFF);
    c.cardBorder = QColor(0xE3, 0xE3, 0xE3);
    c.control = QColor(0xFF, 0xFF, 0xFF);
    c.controlBorder = QColor(0xCF, 0xCF, 0xCF);
    c.controlBorderHover = QColor(0xA6, 0xA6, 0xA6);
    c.button = QColor(0xFB, 0xFB, 0xFB);
    c.buttonHover = QColor(0xF2, 0xF2, 0xF2);
    c.buttonPressed = QColor(0xE8, 0xE8, 0xE8);
    c.text = QColor(0x1B, 0x1B, 0x1B);
    c.secondaryText = QColor(0x5F, 0x5F, 0x5F);
    c.disabledText = QColor(0xA0, 0xA0, 0xA0);
    c.accentHover = withLightness(c.accent, c.accent.lightnessF() + 0.06);
    c.accentPressed = withLightness(c.accent, c.accent.lightnessF() - 0.05);
    c.accentText = QColor(0xFF, 0xFF, 0xFF);
    c.selection = mix(c.card, c.accent, 0.13);
    c.hover = QColor(0xF3, 0xF3, 0xF3);
    c.error = QColor(0xC4, 0x2B, 0x1C);
    c.success = QColor(0x0F, 0x7B, 0x0F);
  } else {
    c.window = QColor(0x20, 0x20, 0x20);
    c.card = QColor(0x2B, 0x2B, 0x2B);
    c.cardBorder = QColor(0x3A, 0x3A, 0x3A);
    c.control = QColor(0x31, 0x31, 0x31);
    c.controlBorder = QColor(0x48, 0x48, 0x48);
    c.controlBorderHover = QColor(0x60, 0x60, 0x60);
    c.button = QColor(0x37, 0x37, 0x37);
    c.buttonHover = QColor(0x3E, 0x3E, 0x3E);
    c.buttonPressed = QColor(0x31, 0x31, 0x31);
    c.text = QColor(0xF3, 0xF3, 0xF3);
    c.secondaryText = QColor(0xB4, 0xB4, 0xB4);
    c.disabledText = QColor(0x6E, 0x6E, 0x6E);
    c.accentHover = withLightness(c.accent, c.accent.lightnessF() - 0.06);
    c.accentPressed = withLightness(c.accent, c.accent.lightnessF() - 0.12);
    c.accentText = QColor(0x10, 0x10, 0x10);
    c.selection = mix(c.card, c.accent, 0.22);
    c.hover = QColor(0x34, 0x34, 0x34);
    c.error = QColor(0xFF, 0x99, 0xA4);
    c.success = QColor(0x6C, 0xCB, 0x5F);
  }
  return c;
}

QPalette paletteFor(const Colors &c)
{
  QPalette p;
  p.setColor(QPalette::Window, c.window);
  p.setColor(QPalette::WindowText, c.text);
  p.setColor(QPalette::Base, c.control);
  p.setColor(QPalette::AlternateBase, c.hover);
  p.setColor(QPalette::ToolTipBase, c.card);
  p.setColor(QPalette::ToolTipText, c.text);
  p.setColor(QPalette::PlaceholderText, c.secondaryText);
  p.setColor(QPalette::Text, c.text);
  p.setColor(QPalette::Button, c.button);
  p.setColor(QPalette::ButtonText, c.text);
  p.setColor(QPalette::BrightText, c.error);
  p.setColor(QPalette::Highlight, c.accent);
  p.setColor(QPalette::HighlightedText, c.accentText);
  p.setColor(QPalette::Link, c.accent);
  p.setColor(QPalette::LinkVisited, c.accent);
  p.setColor(QPalette::Accent, c.accent);
  // Shades Fusion uses for frames and bevels.
  p.setColor(QPalette::Light, c.dark ? c.buttonHover : QColor(0xFF, 0xFF, 0xFF));
  p.setColor(QPalette::Midlight, c.cardBorder);
  p.setColor(QPalette::Mid, c.controlBorder);
  p.setColor(QPalette::Dark, c.controlBorderHover);
  p.setColor(QPalette::Shadow, c.dark ? QColor(0, 0, 0) : QColor(0x80, 0x80, 0x80));
  for (QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
    p.setColor(QPalette::Disabled, role, c.disabledText);
  p.setColor(QPalette::Disabled, QPalette::Highlight, c.controlBorder);
  return p;
}

QString styleSheetFor(const Colors &c)
{
  // @name tokens are replaced with the colours of the scheme below.
  QString qss = QStringLiteral(R"(
QDialog, QWidget#Messages, QWidget#Alarm { background: @window; }

QLabel[role="title"] { font-size: 14pt; font-weight: 600; }
QLabel[role="subtitle"], QLabel[role="secondary"] { color: @secondaryText; }
QLabel[role="section"] { font-weight: 600; margin-top: 4px; margin-left: 2px; }
QLabel[role="sectionInline"] { font-weight: 600; margin-left: 2px; }
QLabel[tone="error"] { color: @error; }

QFrame[role="card"] { background: @card; border: 1px solid @cardBorder; border-radius: 8px; }

QLineEdit, QPlainTextEdit, QSpinBox {
  background: @control; color: @text;
  border: 1px solid @controlBorder; border-radius: 5px;
  padding: 5px 8px;
  selection-background-color: @accent; selection-color: @accentText;
}
QPlainTextEdit { padding: 3px 4px; }
QLineEdit:hover, QPlainTextEdit:hover, QSpinBox:hover { border-color: @controlBorderHover; }
QLineEdit:focus, QPlainTextEdit:focus, QSpinBox:focus {
  border-color: @controlBorder; border-bottom: 2px solid @accent; padding-bottom: 4px;
}
QPlainTextEdit:focus { padding-bottom: 2px; }
QLineEdit[state="ok"], QPlainTextEdit[state="ok"] { border-color: @success; }
QLineEdit[state="error"], QPlainTextEdit[state="error"] { border-color: @error; }
QLineEdit:disabled, QPlainTextEdit:disabled, QSpinBox:disabled { color: @disabledText; }

QSpinBox { padding-right: 26px; }
QSpinBox::up-button, QSpinBox::down-button {
  subcontrol-origin: border; width: 22px; border: none; background: transparent;
}
QSpinBox::up-button { subcontrol-position: top right; margin: 2px 2px 0 0; border-top-right-radius: 4px; }
QSpinBox::down-button { subcontrol-position: bottom right; margin: 0 2px 2px 0; border-bottom-right-radius: 4px; }
QSpinBox::up-button:hover, QSpinBox::down-button:hover { background: @hover; }
QSpinBox::up-arrow { image: url(@chevronUp); width: 10px; height: 10px; }
QSpinBox::down-arrow { image: url(@chevronDown); width: 10px; height: 10px; }

QPushButton {
  background: @button; color: @text;
  border: 1px solid @controlBorder; border-radius: 5px;
  padding: 6px 16px; min-width: 64px;
}
QPushButton:hover { background: @buttonHover; }
QPushButton:pressed { background: @buttonPressed; }
QPushButton:disabled { color: @disabledText; }
QPushButton:checked { border-color: @accent; color: @accent; }
QPushButton[role="primary"], QPushButton:default {
  background: @accent; color: @accentText; border: 1px solid @accent;
}
QPushButton[role="primary"]:hover, QPushButton:default:hover { background: @accentHover; border-color: @accentHover; }
QPushButton[role="primary"]:pressed, QPushButton:default:pressed { background: @accentPressed; border-color: @accentPressed; }
QPushButton[role="link"] {
  background: transparent; border: none; color: @accent; padding: 6px 2px; min-width: 0;
}
QPushButton[role="link"]:hover { text-decoration: underline; }
QPushButton[role="chip"] { padding: 3px 12px; border-radius: 12px; min-width: 0; }

QTableView {
  background: @card; border: 1px solid @cardBorder; border-radius: 8px;
  padding: 4px; outline: 0;
}
QTextBrowser { background: transparent; border: none; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px 1px 2px 0; }
QScrollBar::handle:vertical { background: @controlBorder; border-radius: 3px; min-height: 28px; margin: 0 2px; }
QScrollBar::handle:vertical:hover { background: @controlBorderHover; margin: 0 1px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }

QMenu { background: @card; color: @text; border: 1px solid @cardBorder; padding: 4px; }
QMenu::item { padding: 6px 28px 6px 14px; border-radius: 4px; }
QMenu::item:selected { background: @hover; }
QMenu::item:disabled { color: @disabledText; }
QMenu::separator { height: 1px; background: @cardBorder; margin: 4px 6px; }

QToolTip { background: @card; color: @text; border: 1px solid @cardBorder; padding: 4px 6px; }

QLabel[role="fieldLabel"] { padding-top: 6px; }
QLabel[role="fieldLabelTop"] { padding-top: 8px; }

QFrame#popupCard { background: @card; border: 1px solid @cardBorder; border-radius: 8px; }
QLabel[role="popupTitle"] { font-weight: 600; font-size: 10pt; }
QLabel[role="popupSender"] { font-weight: 600; }
QToolButton#popupClose { border: none; border-radius: 4px; padding: 4px; background: transparent; }
QToolButton#popupClose:hover { background: @hover; }
)");

  const auto name = [](const QColor &color) { return color.name(QColor::HexRgb); };
  const QString variant = c.dark ? QStringLiteral("dark") : QStringLiteral("light");
  // Longer names first, so that @accent does not eat the start of @accentText.
  const QList<QPair<QString, QString> > tokens = {
    {"@controlBorderHover", name(c.controlBorderHover)},
    {"@secondaryText", name(c.secondaryText)},
    {"@controlBorder", name(c.controlBorder)},
    {"@accentPressed", name(c.accentPressed)},
    {"@buttonPressed", name(c.buttonPressed)},
    {"@disabledText", name(c.disabledText)},
    {"@buttonHover", name(c.buttonHover)},
    {"@accentHover", name(c.accentHover)},
    {"@chevronDown", ":/ui/chevron-down-" + variant + ".svg"},
    {"@cardBorder", name(c.cardBorder)},
    {"@accentText", name(c.accentText)},
    {"@chevronUp", ":/ui/chevron-up-" + variant + ".svg"},
    {"@success", name(c.success)},
    {"@control", name(c.control)},
    {"@window", name(c.window)},
    {"@button", name(c.button)},
    {"@accent", name(c.accent)},
    {"@error", name(c.error)},
    {"@hover", name(c.hover)},
    {"@card", name(c.card)},
    {"@text", name(c.text)},
  };
  for (const auto &token : tokens)
    qss.replace(token.first, token.second);
  return qss;
}

bool systemIsDark()
{
  return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

void rebuild()
{
  const bool dark = g_requested == Scheme::Dark || (g_requested == Scheme::System && systemIsDark());
  g_colors = build(dark);
  qApp->setPalette(paletteFor(g_colors));
  qApp->setStyleSheet(styleSheetFor(g_colors));
}

void repolish(QWidget *w)
{
  w->style()->unpolish(w);
  w->style()->polish(w);
  w->update();
}
}

void apply(QApplication &app, Scheme scheme)
{
  // The platform's accent colour, read before our palette replaces it.
  if (!g_systemAccent.isValid())
    g_systemAccent = app.palette().color(QPalette::Accent);
  app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
  g_requested = scheme;
  rebuild();
  if (!g_hooked) {
    g_hooked = true;
    QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, &app, []() {
      if (g_requested == Scheme::System)
        rebuild();
    });
  }
}

const Colors &colors()
{
  if (!g_colors.window.isValid())
    g_colors = build(false);
  return g_colors;
}

void setFieldState(QWidget *field, const char *state)
{
  if (!field)
    return;
  const QString value = QString::fromLatin1(state ? state : "");
  if (field->property("state").toString() == value)
    return;
  field->setProperty("state", value);
  repolish(field);
}

void setTone(QWidget *label, const char *tone)
{
  if (!label)
    return;
  const QString value = QString::fromLatin1(tone ? tone : "");
  if (label->property("tone").toString() == value)
    return;
  label->setProperty("tone", value);
  repolish(label);
}
}

namespace Theme
{
QString plainToolTip(const QString &text)
{
  if (text.isEmpty())
    return QString();
  return QStringLiteral("<qt>") + text.toHtmlEscaped() + QStringLiteral("</qt>");
}
}
