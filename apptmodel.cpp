#include "inf.h"
#include "apptmodel.h"
#include "listroles.h"


#include <QDebug>
#include <QDateTime>
#include <QColor>
#include <QLocale>
#include <QStringList>


ApptModel::ApptModel(QObject *parent) :
  QAbstractTableModel(parent)
{
}

void ApptModel::setAppt(const QList<QString> Id, QMap<QString, QString> nextAlarm, QMap<QString, QString> alarmInstStart, QMap<QString, QString> invId, QMap<QString, QString> name, QMap<QString, QString> loc)
{
  for (int i = 0; i < mId.size(); ++i) {
    if (!Id.contains(mId.at(i))) {
      mnextAlarm.remove(mId.at(i));
      malarmInstStart.remove(mId.at(i));
      minvId.remove(mId.at(i));
      mname.remove(mId.at(i));
      mloc.remove(mId.at(i));
    }
  }
  mId.clear();
  mId.append(Id);
  for (int i = 0; i < mId.size(); ++i) {
    if (!Id.contains(mId.at(i))) {
      mnextAlarm.insert(mId.at(i),nextAlarm.value(mId.at(i))) ;
      malarmInstStart.insert(mId.at(i),alarmInstStart.value(mId.at(i))) ;
      minvId.insert(mId.at(i),invId.value(mId.at(i))) ;
      mname.insert(mId.at(i),name.value(mId.at(i))) ;
      mloc.insert(mId.at(i),loc.value(mId.at(i))) ;
    }
  }
}

mresult ApptModel::checkAppt(const QList<QString> Id)
{
  qint64 now = QDateTime::currentMSecsSinceEpoch();
  QList <QString> toRemove;

  for (int i = 0; i < mId.size(); ++i) {
    QString nextAlarm = mnextAlarm.value(mId.at(i));
    if (QDateTime::fromMSecsSinceEpoch(nextAlarm.toLongLong()).toMSecsSinceEpoch() > now) {
      toRemove.append(mId.at(i));
    }
  }

  for (int i = 0; i < mId.size(); ++i) {
    if (!Id.contains(mId.at(i))) {
      toRemove.append(mId.at(i));
    }
  }

  for (int i = 0; i < toRemove.size(); ++i) {
    //qDebug() << toRemove.at(i);
    int ind = mId.indexOf(toRemove.at(i));
    beginRemoveRows(QModelIndex(), ind, ind);
    mId.removeAt(ind);
    mnextAlarm.remove(toRemove.at(i));
    malarmInstStart.remove(toRemove.at(i));
    minvId.remove(toRemove.at(i));
    mname.remove(toRemove.at(i));
    mloc.remove(toRemove.at(i));
    endRemoveRows();
  }
  mresult r;
  r.setresult(mId.size(),0,toRemove.size(),0);
  return r;
}

mresult ApptModel::checkAppt(const QList<inf_appt> &listAppt)
{
  qint64 now = QDateTime::currentMSecsSinceEpoch();
  QList <inf_appt> toRemove;
  QList <inf_appt> toRemoveBlack;
  QList <inf_appt> toAppend;
  inf_appt A,B;
  qint64 start = 0,end = 0,alarm = 0;

  for (int i = 0; i < black.size(); ++i) {
    A = black.at(i);
    start = A.getmalarmInstStart().toLongLong();
    end = start + A.getmdur().toLongLong();
    if(!listAppt.contains(A)) {
      if (now > end) {
        toRemoveBlack.append(A);
      }
    }
  }
  for (int i = 0; i < listAppt.size(); ++i) {
    A = listAppt.at(i);
    start = A.getmalarmInstStart().toLongLong();
    end = start + A.getmdur().toLongLong();
    alarm = A.getmnextAlarm().toLongLong();
    if (black.contains(A)) {
      toRemove.append(A);
      continue;
    }
    if(alarm > now) {
      toRemove.append(A);
    } else {
      if(alarm > now) {
        toAppend.append(A);
      }
      if((alarm == 0) &&
          ((now < start) || (now > end))) {
        toRemove.append(A);
      } else {
        toAppend.append(A);
      }
    }
  }

  for (int i = 0; i < Appt.size(); ++i) {
    A = Appt.at(i);
    if (!listAppt.contains(A)) {
      toRemove.append(A);
    }
  }

  for (int i = 0; i < toRemove.size(); ++i) {
    inf_appt rm = toRemove.at(i);
    if(Appt.contains(rm)) {
      int ind = Appt.indexOf(rm);
      beginRemoveRows(QModelIndex(), ind, ind);
      Appt.removeAll(rm);
      endRemoveRows();
    }
  }

  int k = 0;
  for (int i = 0; i < toAppend.size(); ++i) {
    A = toAppend.at(i);
    k = 0;
    if(!Appt.contains(A)) {
      for ( int j = 0; j < Appt.size(); ++j) {
        B = Appt.at(j);
        //qDebug() << A.getmname() <<A.getmalarmInstStart() << B.getmalarmInstStart()<< B.getmname();
        if(A.getmalarmInstStart().toLongLong() < B.getmalarmInstStart().toLongLong()) {
          k = j + 1;
        }
      }
      beginInsertRows(QModelIndex(), k, k );
      //qDebug() << k<< A.getmname();
      Appt.insert(k,A);
      endInsertRows();
    }
  }


//    for (int i = 0; i < toAppend.size(); ++i) {
//        inf in = toAppend.at(i);
//        if(!Appt.contains(in)){
//            beginInsertRows(QModelIndex(), Appt.size() + 1, Appt.size() +1 );
//            Appt.append(in);
//            endInsertRows();
//        }
//    }

  for (int i = 0; i < toRemoveBlack.size(); ++i) {
    inf_appt rm = toRemoveBlack.at(i);
    black.removeAll(rm);
  }
  //qDebug() <<toAppend.size()<<toRemove.size()<<black.size() << Appt.size();
  mresult r;
  r.setresult(Appt.size(),toAppend.size(),toRemove.size(),black.size());
  return r;
}

int ApptModel::dismissAppt(inf_appt infor)
{
  if(!black.contains(infor)) {
    black.append(infor);
    //qDebug() << "dismiss black"  << infor.getstr();
  }

  //    if(Appt.contains(infor)){
  //        int ind = Appt.indexOf(infor);
  //        beginRemoveRows(QModelIndex(), ind, ind);
  //        Appt.removeOne(infor);
  //        endRemoveRows();
  //    }


  return 0;
}

int ApptModel::appendAppt(const QString Id, QString nextAlarm, QString alarmInstStart, QString invId, QString name, QString loc)
{
  qint64 now = QDateTime::currentMSecsSinceEpoch();

  //qDebug() << "id: " << Id << " now: " << now << " nextAlarm: " << nextAlarm << " alarmInstStart: " << alarmInstStart << invId << name << loc;

  if (QDateTime::fromMSecsSinceEpoch(nextAlarm.toLongLong()).toMSecsSinceEpoch() > now) {
    return mId.size();
  }

  if (malarmInstStart.contains(Id)) {
    mnextAlarm.insert(Id,nextAlarm);//Когда уведомить
    malarmInstStart.insert(Id,alarmInstStart);//Начало мероприятия
    minvId.insert(Id,invId) ;
    mname.insert(Id,name) ;
    mloc.insert(Id,loc) ;
    emit dataChanged(QModelIndex(),QModelIndex());
    return mId.size();
  }


  beginInsertRows(QModelIndex(), mId.size() + 1, mId.size() +1 );
  mId.append(Id);
  mnextAlarm.insert(Id,nextAlarm);//Когда уведомить
  malarmInstStart.insert(Id,alarmInstStart);//Начало мероприятия
  minvId.insert(Id,invId) ;
  mname.insert(Id,name) ;
  mloc.insert(Id,loc) ;
  endInsertRows();


  return mId.size();
}

void ApptModel::getAppt(int row, inf_appt &infor)
{

  inf_appt id = Appt.at(row);
  infor = id;

}


void ApptModel::upd()
{

  //this->reset();

  QModelIndex topLeft = index(0, 0);
  QModelIndex bottomRight = index(rowCount() - 1, columnCount() - 1);
  emit dataChanged(topLeft, bottomRight);

}


QString ApptModel::getMsg()
{
  inf_appt A;
  QString res = "";
  for (int i = 0; i < Appt.size(); ++i) {
    A = Appt.at(i);
    res = res + "\n "+ A.getstrMsg();
  }
  return res;

}


int ApptModel::rowCount(const QModelIndex &parent) const
{
  return Appt.size();
}

int ApptModel::columnCount(const QModelIndex &parent) const
{
  return 1;
}

QVariant ApptModel::data(const QModelIndex &index, int role) const
{

  if (!index.isValid() || index.row() >= Appt.size())
    return QVariant();

  inf_appt row = Appt.at(index.row());
  qint64 now = QDateTime::currentMSecsSinceEpoch();
  qint64 msecs = 0, start = 0,end = 0;
  start = row.getmalarmInstStart().toLongLong();
  end = start + row.getmdur().toLongLong();

  if (index.column() == 0) {
    // ReminderDelegate draws the row from these plain strings.
    QString formattedTimeRange,formattedTime;

    const bool overdue = now > start;
    if (overdue) {
      msecs = now - start;
      formattedTime = tr("Overdue by ");
    } else {
      formattedTime = tr("In ");
      msecs = start - now;
    }
    long long days = msecs/86400000;
    long long hours = (msecs - (days * 86400000))/(1000*60*60);
    long long minutes = (msecs-(hours*1000*60*60)- (days * 86400000))/(1000*60);

    if(days)
      formattedTime.append(tr("%1 days").arg(days));
    else if(hours)
      formattedTime.append(tr("%1 hours,").arg(hours) + " " + tr("%1 minutes").arg(minutes));
    else
      formattedTime.append(tr("%1 minutes").arg(minutes));

    if(days)
      if(qAbs(end - start) >= 86400000)
        formattedTimeRange = QString("%1 - %2").arg( QLocale().toString(QDateTime::fromMSecsSinceEpoch(start), QLocale::ShortFormat)).arg( QLocale().toString(QDateTime::fromMSecsSinceEpoch(end), QLocale::ShortFormat));
      else
        formattedTimeRange = QString("%1 - %2").arg( QLocale().toString(QDateTime::fromMSecsSinceEpoch(start), QLocale::ShortFormat)).arg( QDateTime::fromMSecsSinceEpoch(end).toString("hh:mm"));
    else if(qAbs(end - start) >= 86400000)
      formattedTimeRange = QString("%1 - %2").arg( QLocale().toString(QDateTime::fromMSecsSinceEpoch(start), QLocale::ShortFormat)).arg( QLocale().toString(QDateTime::fromMSecsSinceEpoch(end), QLocale::ShortFormat));
    else
      formattedTimeRange = QString("%1 - %2").arg( QDateTime::fromMSecsSinceEpoch(start).toString("hh:mm")).arg( QDateTime::fromMSecsSinceEpoch(end).toString("hh:mm"));

    switch (role) {
      case Qt::DisplayRole:
        return QStringList({row.getmname(), formattedTimeRange, formattedTime}).join('\n');
      case ListRole::Title:
        return row.getmname();
      case ListRole::Time:
        return formattedTimeRange;
      case ListRole::Status:
        return formattedTime;
      case ListRole::Overdue:
        return overdue;
      default:
        return QVariant();
    }
  }

  if (role != Qt::DisplayRole)
    return QVariant();

  if (index.column() == 1) {
    QString formattedTime;
    if(qAbs(end - start) >= 86400000)//"dd.MM.yy hh:mm"
      formattedTime = QString("%1 - %2").arg( QLocale::system().toString(QDateTime::fromMSecsSinceEpoch(start), QLocale::ShortFormat)).arg( QDateTime::fromMSecsSinceEpoch(end).toString("dd.MM.yy hh:mm"));
    else//"hh:mm"
      formattedTime = QString("%1 - %2").arg( QLocale::system().toString(QDateTime::fromMSecsSinceEpoch(start), QLocale::ShortFormat)).arg( QDateTime::fromMSecsSinceEpoch(end).toString("hh:mm"));
    return formattedTime;
  } else if (index.column() == 2) {
    QString formattedTime;
    if (now > start) {
      msecs = now - start;
      formattedTime.append(tr("Overdue by "));
    } else {
      formattedTime.append(tr("In "));
      msecs = start - now;
    }
    long long days = msecs/86400000;
    long long hours = (msecs - (days * 86400000))/(1000*60*60);
    long long minutes = (msecs-(hours*1000*60*60)- (days * 86400000))/(1000*60);
    long long seconds = (msecs-(minutes*1000*60)-(hours*1000*60*60)- (days * 86400000))/1000;

    if(days)
      formattedTime.append(QString( tr("%1 days")).arg(days, 2, 10, QLatin1Char('0')));

    else if(hours)
      formattedTime.append(QString(tr("%1 hours,")).arg(hours, 2, 10, QLatin1Char('0')) + " " +
                           QString( tr("%1 minutes") ).arg(minutes, 2, 10, QLatin1Char('0')));
    else
      formattedTime.append(QString( tr("%1 minutes") ).arg(minutes, 2, 10, QLatin1Char('0')));



    //        formattedTime.append(by +
    //                             QString("%1").arg(hours, 2, 10, QLatin1Char('0')) + ":" +
    //                             QString( "%1" ).arg(minutes, 2, 10, QLatin1Char('0')) + ":" +
    //                             QString( "%1" ).arg(seconds, 2, 10, QLatin1Char('0')));
    return formattedTime;
  } else if (index.column() == 3)
    return row.getmloc();
  else if (index.column() == 4)
    return row.getmname();
  if (index.column() == 5)
    return row.getmloc();

  return QVariant();
}

QVariant ApptModel::headerData(int section, Qt::Orientation orientation, int role) const
{
  //if (role == Qt::SizeHintRole)

  if (role != Qt::DisplayRole) {
    return QVariant();
  }


  if (orientation == Qt::Horizontal) {
    switch (section) {
      case 0:
        return tr("Subject");
      case 1:
        return tr("When");
      case 2:
        return tr("Expires");
      case 3:
        return tr("Location");

      case 4:
        return tr("name");
      case 5:
        return tr("loc");
      default:
        return QVariant();
    }
  } else
    QString::number(section);
  return QVariant();

}
