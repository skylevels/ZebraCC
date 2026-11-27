#ifndef ELIDEDLABEL_H
#define ELIDEDLABEL_H

#include <QLabel>

// A one-line label that cuts its text with "..." instead of growing. It never asks the
// layout for more width, so a long status or filter text cannot change a window's size.
// The text is always shown as plain text.
class ElidedLabel : public QLabel
{
  Q_OBJECT
public:
  explicit ElidedLabel(QWidget *parent = nullptr);

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent *event) override;
};

#endif // ELIDEDLABEL_H
