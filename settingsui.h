#ifndef SETTINGSUI_H
#define SETTINGSUI_H

class QDialog;
namespace Ui
{
class Zebra;
}

// Finishes the settings window after setupUi(): the logo, the captions of the
// Save/Cancel buttons, the height of the filter fields, the fit to the screen and the
// About page. Kept apart from the Zebra class so that the screenshot test can build
// the window without the network and tray parts.
void decorateSettingsWindow(Ui::Zebra *ui, QDialog *dialog);

// The window has one size, decided by its contents. When that is taller than the
// screen's work area (availableHeight, without the taskbar), the cards scroll so that
// the Save and Cancel buttons stay on the screen. Done on every showing of the window,
// as a remote session can come back with another screen size.
void fitSettingsToScreen(Ui::Zebra *ui, QDialog *dialog, int availableHeight);

#endif // SETTINGSUI_H
