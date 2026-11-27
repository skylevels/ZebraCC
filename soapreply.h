#ifndef SOAPREPLY_H
#define SOAPREPLY_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

// One <soap:Fault>: the Zimbra error code and the human readable reason.
struct SoapFault {
  QString code;   // soap:Detail/Error/Code, e.g. "service.AUTH_EXPIRED"
  QString text;   // soap:Reason/soap:Text

  // The auth token is no longer accepted: log in again, this is not an error.
  bool isAuthGone() const;
  // Wrong login or password: never retry on our own, the account may get locked.
  bool isAuthFailed() const;
};

// SearchResponse/c - one unread conversation.
struct SoapConversation {
  QString id;              // c/@id
  QString date;            // c/@d
  QString flags;           // c/@sf
  QString firstMessageId;  // m[1]/@id
  // The most recent sender (the last <e> of the conversation):
  QString address;         // e/@a
  QString domain;          // e/@d
  QString name;            // e/@p
  QString subject;         // su
  QString fragment;        // fr
};

// SearchResponse/appt - one calendar item.
struct SoapAppointment {
  QString id;              // appt/@id
  QString duration;        // appt/@dur
  QString name;            // appt/@name
  QString location;        // appt/@loc
  QString instStart;       // inst[1]/@s
  QString instDueDate;     // inst[1]/@dueDate
  QString alarmInstStart;  // alarmData/@alarmInstStart
  QString nextAlarm;       // alarmData/@nextAlarm
};

// Everything the notifier needs from one Zimbra SOAP 1.2 response.
struct SoapReply {
  bool isEnvelope = false;      // well formed and the root is soap:Envelope
  QString parseError;

  QString sessionId;            // Header/context/session
  QString changeToken;          // Header/context/change/@token
  QString serverVersion;        // Header/context/refresh/version (only when a session is created)
  QString authToken;            // Body/AuthResponse/authToken
  bool twoFactorRequired = false;

  int searchResponses = 0;
  QList<SoapFault> faults;
  QList<SoapConversation> conversations;
  QList<SoapAppointment> appointments;
  QStringList dismissedIds;     // DismissCalendarItemAlarmResponse/appt/@calItemId

  static SoapReply parse(const QByteArray &xml);
};

#endif // SOAPREPLY_H
