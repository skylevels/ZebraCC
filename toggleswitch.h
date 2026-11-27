#ifndef TOGGLESWITCH_H
#define TOGGLESWITCH_H

#include <QCheckBox>

// An on/off switch in the style of Windows 11 settings. It is a QCheckBox underneath
// (isChecked, checkState, stateChanged all work as before), only drawn differently.
class ToggleSwitch : public QCheckBox
{
  Q_OBJECT
public:
  explicit ToggleSwitch(QWidget *parent = nullptr);
  explicit ToggleSwitch(const QString &text, QWidget *parent = nullptr);

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent *event) override;
  bool hitButton(const QPoint &pos) const override;
};

#endif // TOGGLESWITCH_H
