#include "messages.h"

#include "messmodel.h"
#include "listroles.h"
#include "tabledelegate.h"
#include "inf.h"
#include "ui_messages.h"
#include "theme.h"

#include <QDebug>

Messages::Messages(QWidget *parent) :
  QWidget(parent),
  ui(new Ui::Messages)
{
  ui->setupUi(this);
  // Shows the filter, which holds sender addresses taken from mail: plain text only.
  ui->label->setTextFormat(Qt::PlainText);

  // The close button has to be asked for explicitly once any title bar hint is given;
  // without Qt::WindowCloseButtonHint Windows shows it greyed out.
  this->setWindowFlags( Qt::Window| Qt::WindowTitleHint| Qt::WindowCloseButtonHint| Qt::WindowStaysOnTopHint );

  connect (this, SIGNAL ( emul (QString)), this->parent(), SLOT ( sendRead(QString )));
  connect (this, SIGNAL ( filter (QString)), this->parent(), SLOT ( addtoFilter(QString )));



  connect (this, SIGNAL ( open ()), this->parent(), SLOT ( viewMail()));
  connect (this, SIGNAL ( openMessage (QString)), this->parent(), SLOT ( viewMessage(QString)));



  ui->label->clear();
  ui->label->hide();
  Model = new Messmodel(this);
  delegat = new MailDelegate(this);

  ui->tableView->setModel(Model);
  ui->tableView->hideColumn(0);


  ui->tableView->setItemDelegate(delegat);
  // Hover highlight for the rows painted by MailDelegate.
  ui->tableView->setMouseTracking(true);
  ui->tableView->viewport()->setAttribute(Qt::WA_Hover);
  ui->tableView->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  ui->tableView->resizeRowsToContents();

  // A double click opens that message in the browser, like "Open" with it chosen.
  connect(ui->tableView, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
    const QString id = Model->getId(index.row());
    if (!id.isEmpty())
      emit openMessage(id);
  });
}

Messages::~Messages()
{
  delete ui;
}

mresult Messages::check(const QList<inf_mail> list)
{
  mresult a = Model->check(list);
  //ui->tableView->model()->sort(0);
  ui->tableView->resizeRowsToContents();
  return a;
}

QList<NotificationPopup::MailLine> Messages::summary() const
{
  // The same texts as the rows of the list (see Messmodel::data()).
  QList<NotificationPopup::MailLine> lines;
  for (int row = 0; row < Model->rowCount(); ++row) {
    const QModelIndex index = Model->index(row, 1);
    lines.append({index.data(ListRole::Title).toString(), index.data(ListRole::Subject).toString(),
                  index.data(ListRole::Time).toString()});
  }
  return lines;
}

int Messages::cnt()
{
  int hiddenrow = 0;
  for( int i=0; i<Model->rowCount(); i++) {
    if( ui->tableView->isRowHidden(i))
      hiddenrow++;
  }

  int a = Model->rowCount() - hiddenrow;
  ui->tableView->resizeRowsToContents();
  return a;
}

void Messages::acceptRead()
{
  inf_mail infor;

  int hiddenrow = 0;

  QModelIndexList selectedList = ui->tableView->selectionModel()->selectedRows();

  if (!selectedList.count()) {
    ui->tableView->selectAll();
    selectedList = ui->tableView->selectionModel()->selectedRows();

  }
  ui->tableView->setUpdatesEnabled(false);

  QString idlst,id;
  for( int i=0; i<selectedList.count(); i++) {
    QModelIndex mi = selectedList.at(i);
    ui->tableView->hideRow(mi.row());
    id = Model->getId(mi.row());
    if (!id.isEmpty())
      if (idlst.isEmpty())
        idlst = id;
      else
        idlst = idlst+","+id;
  }
  emit emul(idlst);
  ui->tableView->setUpdatesEnabled(true);
  ui->tableView->clearSelection();

  for( int i=0; i<Model->rowCount(); i++) {
    if( ui->tableView->isRowHidden(i))
      hiddenrow++;
  }


  if(!(Model->rowCount() - hiddenrow))
    this->close();
}

// "Open": the chosen message opens in the browser. With several chosen, or none chosen
// and several in the list, the mailbox opens, as it always did.
void Messages::acceptOpen()
{
  const QString id = chosenMessage();
  if (id.isEmpty())
    emit open();
  else
    emit openMessage(id);
}

// The message "Open" is about: the only one selected, or else the only one in the list.
QString Messages::chosenMessage() const
{
  const QModelIndexList selected = ui->tableView->selectionModel()->selectedRows();
  if (selected.count() == 1)
    return Model->getId(selected.first().row());
  if (!selected.isEmpty())
    return QString();
  int only = -1;
  for (int row = 0; row < Model->rowCount(); ++row) {
    if (ui->tableView->isRowHidden(row))   // already marked as read
      continue;
    if (only >= 0)
      return QString();
    only = row;
  }
  return only >= 0 ? Model->getId(only) : QString();
}

void Messages::acceptFilter()
{

  inf_mail infor;

  QModelIndexList selectedList = ui->tableView->selectionModel()->selectedRows();

  if (!selectedList.count()) {
    ui->tableView->selectAll();
    selectedList = ui->tableView->selectionModel()->selectedRows();

  }

  for( int i=0; i<selectedList.count(); i++) {
    QModelIndex mi = selectedList.at(i);
    emit filter(Model->getFrom(mi.row()));
  }
  //ui->tableView->clearSelection();

}

void Messages::filterOK(QString s)
{
  // The label cuts a long text by itself; the whole of it is in the tooltip.
  const QString text = s.isEmpty() ? QString() : tr("Filter: %1").arg(s);
  ui->label->setText(text);
  ui->label->setToolTip(Theme::plainToolTip(text));
  ui->label->setVisible(!s.isEmpty());
}


void Messages::slotLoadTransaction(const QItemSelection & sel, const QItemSelection & desel)
{


  //    QModelIndexList selectedList = ui->tableView->selectionModel()->selectedRows();
  //    int a =  selectedList.count();
  //    if (a == 1 ){
  //        ui->pushButton->setText(tr("Mark as read"));
  //        //ui->pushButton->setDisabled(true);
  //    }else{
  //        ui->pushButton->setText(tr("Mark as read"));

  //        //ui->pushButton->setDisabled(false);
  //    }


}
