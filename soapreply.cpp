#include "soapreply.h"

#include <QXmlStreamReader>

namespace
{
const QLatin1String NS_SOAP("http://www.w3.org/2003/05/soap-envelope");
const QLatin1String NS_ZIMBRA("urn:zimbra");
const QLatin1String NS_ACCOUNT("urn:zimbraAccount");
const QLatin1String NS_MAIL("urn:zimbraMail");

struct Name {
  QString ns;
  QString local;

  bool is(QLatin1String n, const char *l) const
  {
    return ns == n && local == QLatin1String(l);
  }
};

// Reads the text of the current element and leaves the reader on its end tag,
// so the caller must not push this element on the path.
QString elementText(QXmlStreamReader &xml)
{
  return xml.readElementText(QXmlStreamReader::IncludeChildElements);
}
}

bool SoapFault::isAuthGone() const
{
  return code == QLatin1String("service.AUTH_EXPIRED")
         || code == QLatin1String("service.AUTH_REQUIRED");
}

bool SoapFault::isAuthFailed() const
{
  return code == QLatin1String("account.AUTH_FAILED")
         || text.contains(QLatin1String("authentication failed for"));
}

SoapReply SoapReply::parse(const QByteArray &data)
{
  SoapReply out;
  QXmlStreamReader xml(data);

  QList<Name> path;                 // open elements, the current one excluded
  SoapConversation conv;
  int convDepth = -1;               // path size while inside <c>, -1 otherwise
  bool convHasMessage = false;
  SoapAppointment appt;
  int apptDepth = -1;
  bool apptHasInst = false;
  bool apptHasAlarm = false;
  SoapFault fault;
  int faultDepth = -1;

  while (!xml.atEnd()) {
    const QXmlStreamReader::TokenType token = xml.readNext();

    if (token == QXmlStreamReader::StartElement) {
      const Name me{xml.namespaceUri().toString(), xml.name().toString()};
      const Name parent = path.isEmpty() ? Name() : path.last();
      const QXmlStreamAttributes attrs = xml.attributes();
      const auto attr = [&attrs](const char *name) {
        return attrs.value(QLatin1String(name)).toString();
      };

      if (path.isEmpty()) {
        out.isEnvelope = me.is(NS_SOAP, "Envelope");
        if (!out.isEnvelope)
          break;
      }

      // --- /Envelope/Header/context ---------------------------------------
      const bool inContext = path.size() == 3 && parent.is(NS_ZIMBRA, "context")
                             && path.at(1).is(NS_SOAP, "Header");
      if (inContext && me.is(NS_ZIMBRA, "session")) {
        out.sessionId = elementText(xml).trimmed();
        continue;
      }
      if (inContext && me.is(NS_ZIMBRA, "change")) {
        out.changeToken = attr("token").trimmed();
      } else if (me.is(NS_ZIMBRA, "version") && parent.is(NS_ZIMBRA, "refresh")) {
        out.serverVersion = elementText(xml).trimmed();
        continue;
      }

      // --- /Envelope/Body/AuthResponse ------------------------------------
      const bool inAuth = path.size() == 3 && parent.is(NS_ACCOUNT, "AuthResponse")
                          && path.at(1).is(NS_SOAP, "Body");
      if (inAuth && me.is(NS_ACCOUNT, "authToken")) {
        out.authToken = elementText(xml).trimmed();
        continue;
      }
      if (inAuth && me.is(NS_ACCOUNT, "twoFactorAuthRequired")) {
        out.twoFactorRequired = elementText(xml).trimmed() == QLatin1String("true");
        continue;
      }

      // --- faults, also the ones nested in a BatchResponse -----------------
      if (me.is(NS_SOAP, "Fault") && faultDepth < 0) {
        fault = SoapFault();
        faultDepth = path.size();
      } else if (faultDepth >= 0) {
        if (me.is(NS_SOAP, "Text") && parent.is(NS_SOAP, "Reason")) {
          fault.text = elementText(xml).trimmed();
          continue;
        }
        if (me.is(NS_ZIMBRA, "Code") && parent.is(NS_ZIMBRA, "Error")) {
          fault.code = elementText(xml).trimmed();
          continue;
        }
      }

      // --- SearchResponse ---------------------------------------------------
      if (me.is(NS_MAIL, "SearchResponse")) {
        out.searchResponses++;
      } else if (parent.is(NS_MAIL, "SearchResponse") && me.is(NS_MAIL, "c")) {
        conv = SoapConversation();
        conv.id = attr("id");
        conv.date = attr("d");
        conv.flags = attr("sf");
        convDepth = path.size();
        convHasMessage = false;
      } else if (parent.is(NS_MAIL, "SearchResponse") && me.is(NS_MAIL, "appt")) {
        appt = SoapAppointment();
        appt.id = attr("id");
        appt.duration = attr("dur");
        appt.name = attr("name");
        appt.location = attr("loc");
        apptDepth = path.size();
        apptHasInst = false;
        apptHasAlarm = false;
      } else if (convDepth >= 0 && path.size() == convDepth + 1) {
        // direct children of <c>
        if (me.is(NS_MAIL, "m")) {
          if (!convHasMessage) {
            conv.firstMessageId = attr("id");
            convHasMessage = true;
          }
        } else if (me.is(NS_MAIL, "e")) {
          // Senders are listed oldest first; keep the most recent one.
          conv.address = attr("a");
          conv.domain = attr("d");
          conv.name = attr("p");
        } else if (me.is(NS_MAIL, "su")) {
          conv.subject = elementText(xml);
          continue;
        } else if (me.is(NS_MAIL, "fr")) {
          conv.fragment = elementText(xml);
          continue;
        }
      } else if (apptDepth >= 0 && path.size() == apptDepth + 1) {
        // direct children of <appt>
        if (me.is(NS_MAIL, "inst")) {
          if (!apptHasInst) {
            appt.instStart = attr("s");
            appt.instDueDate = attr("dueDate");
            apptHasInst = true;
          }
        } else if (me.is(NS_MAIL, "alarmData")) {
          if (!apptHasAlarm) {
            appt.alarmInstStart = attr("alarmInstStart");
            appt.nextAlarm = attr("nextAlarm");
            apptHasAlarm = true;
          }
        }
      }

      // --- DismissCalendarItemAlarmResponse ---------------------------------
      if (parent.is(NS_MAIL, "DismissCalendarItemAlarmResponse") && me.is(NS_MAIL, "appt")
          && attrs.hasAttribute(QLatin1String("calItemId"))) {
        out.dismissedIds.append(attr("calItemId"));
      }

      path.append(me);
    } else if (token == QXmlStreamReader::EndElement) {
      if (!path.isEmpty())
        path.removeLast();
      if (convDepth >= 0 && path.size() == convDepth) {
        out.conversations.append(conv);
        convDepth = -1;
      }
      if (apptDepth >= 0 && path.size() == apptDepth) {
        out.appointments.append(appt);
        apptDepth = -1;
      }
      if (faultDepth >= 0 && path.size() == faultDepth) {
        out.faults.append(fault);
        faultDepth = -1;
      }
    }
  }

  if (xml.hasError()) {
    // A truncated or damaged answer must not be mistaken for an empty mailbox.
    out.isEnvelope = false;
    out.parseError = xml.errorString();
  }
  return out;
}
