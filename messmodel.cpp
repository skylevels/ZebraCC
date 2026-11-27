#include "messmodel.h"
#include "listroles.h"

#include <QDateTime>
#include <QDebug>
#include <QStringList>

Messmodel::Messmodel(QObject *parent) :
  QAbstractTableModel(parent)
{
}


int Messmodel::rowCount(const QModelIndex &parent) const
{
  return Infmail.size();
}

int Messmodel::columnCount(const QModelIndex &parent) const
{
  return 2;
}

QVariant Messmodel::data(const QModelIndex &index, int role) const
{
  if (!index.isValid() || index.row() >= Infmail.size())
    return QVariant();

  inf_mail row = Infmail.at(index.row());

  if (index.column() == 0)
    return role == Qt::DisplayRole ? QVariant(row.getdate().toLongLong()) : QVariant();
  if (index.column() != 1)
    return QVariant();

  // MailDelegate draws the row from these plain strings. Nothing that came with a
  // message is ever handed to a rich text renderer.
  const qint64 now = QDateTime::currentMSecsSinceEpoch();
  const qint64 messageDate = row.getdate().toLongLong();
  const QDateTime when = QDateTime::fromMSecsSinceEpoch(messageDate);
  const QString date = (now - messageDate) >= 86400000 ? when.toString("dd.MM.yy hh:mm")
                       : when.toString("hh:mm");
  const QString name = row.getname().simplified();
  const QString from = row.getfrom().simplified();

  switch (role) {
    case Qt::DisplayRole:
      return QStringList({name.isEmpty() ? from : name + " <" + from + ">",
                          row.getsubject(), row.getfragment(), date}).join('\n');
    case ListRole::Title:
      return name.isEmpty() ? from : name;
    case ListRole::Detail:
      return name.isEmpty() ? QString() : from;
    case ListRole::Subject:
      return row.getsubject();
    case ListRole::Body:
      return row.getfragment();
    case ListRole::Time:
      return date;
    default:
      return QVariant();
  }
}

QVariant Messmodel::headerData(int section, Qt::Orientation orientation, int role) const
{
  //if (role == Qt::SizeHintRole)

  if (role != Qt::DisplayRole) {
    return QVariant();
  }
  if (orientation == Qt::Horizontal) {
    switch (section) {
      case 0:
        return tr("№");
      case 1:
        return tr("Date");
      case 2:
        return tr("From/Subject/Fragment");
      case 3:
        return tr("Subject - fragment");
      case 4:
        return tr("Fragment");

      default:
        return QVariant();
    }
  } else
    QString::number(section);
  return QVariant();
}

mresult Messmodel::check(const QList<inf_mail> &list)
{
  //qint64 now = QDateTime::currentMSecsSinceEpoch();
  QList <inf_mail> toRemove;
  QList <inf_mail> toAppend;
  inf_mail A,B;

  for (int i = 0; i < list.size(); ++i) {
    A = list.at(i);
    if(!Infmail.contains(A)) {
      toAppend.append(A);
    }
  }
  for (int i = 0; i < Infmail.size(); ++i) {
    A = Infmail.at(i);
    if (!list.contains(A)) {
      toRemove.append(A);
    }
  }
  for (int i = 0; i < toRemove.size(); ++i) {
    A = toRemove.at(i);
    if(Infmail.contains(A)) {
      int ind = Infmail.indexOf(A);
      beginRemoveRows(QModelIndex(), ind, ind);
      Infmail.removeAll(A);
      endRemoveRows();
    }
  }
  int k = 0;
  for (int i = 0; i < toAppend.size(); ++i) {
    A = toAppend.at(i);
    k = 0;
    if(!Infmail.contains(A)) {
      for ( int j = 0; j < Infmail.size(); ++j) {
        B = Infmail.at(j);
        if(A.getdate().toLongLong() < B.getdate().toLongLong()) {
          k = j + 1;
        }
      }
      beginInsertRows(QModelIndex(), k, k );
      Infmail.insert(k,A);
      endInsertRows();
    }
  }
  mresult r;
  r.setresult(Infmail.size(),toAppend.size(),toRemove.size());
  return r;
}

QString Messmodel::getId(int row)
{
  if (row < Infmail.size()) {
    inf_mail id = Infmail.at(row);
    return id.getmid();
  }
  return "";

}

QString Messmodel::getFrom(int row)
{
  if (row < Infmail.size()) {
    inf_mail id = Infmail.at(row);
    return id.getfrom();
  }
  return "";
}

