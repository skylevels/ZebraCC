#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QString>

class QApplication;
class QWidget;

// The look of the whole program: the Fusion style with a light or dark palette and a
// style sheet in the spirit of Windows 11. It follows the Windows "app mode" setting
// (light/dark) and the accent colour, and switches on the fly when they change.
namespace Theme
{
enum class Scheme { System, Light, Dark };

// Call once, right after QApplication is created. Scheme::Light/Dark force a scheme
// (used by the screenshot test); Scheme::System follows Windows.
void apply(QApplication &app, Scheme scheme = Scheme::System);

struct Colors {
  bool dark = false;
  QColor window, card, cardBorder;
  QColor control, controlBorder, controlBorderHover;
  QColor button, buttonHover, buttonPressed;
  QColor text, secondaryText, disabledText;
  QColor accent, accentHover, accentPressed, accentText;
  QColor selection, hover;
  QColor error, success;
};

// Colours of the current scheme, for widgets that paint themselves.
const Colors &colors();

// Marks an input field for the style sheet: "" normal, "ok" (valid, connected) or "error".
void setFieldState(QWidget *field, const char *state);

// Text colour of a label: "" secondary text, "error".
void setTone(QWidget *label, const char *tone);

// A tooltip that shows text exactly as it is: Qt would take text that looks like HTML
// for rich text, and these texts come from mail and from the server.
QString plainToolTip(const QString &text);
}

#endif // THEME_H
