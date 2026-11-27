// Console self-test for SoapReply::parse(). No test framework: every CHECK prints
// its line on failure and the process exits with the number of failed checks.
#include "../soapreply.h"
#include "../soaprequest.h"

#include <QByteArray>
#include <QDebug>

static int failures = 0;

#define CHECK(cond) \
  do { if (!(cond)) { ++failures; qCritical("FAILED line %d: %s", __LINE__, #cond); } } while (false)
#define CHECK_EQ(a, b) \
  do { if (!((a) == (b))) { ++failures; qCritical() << "FAILED line" << __LINE__ << #a << "==" << #b << "got" << (a); } } while (false)

static const char kEnvOpen[] = "<soap:Envelope xmlns:soap=\"http://www.w3.org/2003/05/soap-envelope\">";

static void testFault()
{
  // Verbatim answer of a Zimbra server to a request without a token.
  const QByteArray xml = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"/></soap:Header><soap:Body><soap:Fault><soap:Code>"
    "<soap:Value>soap:Sender</soap:Value></soap:Code><soap:Reason><soap:Text>no valid authtoken present"
    "</soap:Text></soap:Reason><soap:Detail><Error xmlns=\"urn:zimbra\"><Code>service.AUTH_REQUIRED</Code>"
    "<Trace>qtp440737101-208544:1795769619387:99cc02ff7a6df528</Trace></Error></soap:Detail></soap:Fault>"
    "</soap:Body></soap:Envelope>";
  const SoapReply r = SoapReply::parse(xml);
  CHECK(r.isEnvelope);
  CHECK_EQ(r.faults.size(), 1);
  if (r.faults.size() == 1) {
    CHECK_EQ(r.faults.at(0).code, QString("service.AUTH_REQUIRED"));
    CHECK_EQ(r.faults.at(0).text, QString("no valid authtoken present"));
    CHECK(r.faults.at(0).isAuthGone());
    CHECK(!r.faults.at(0).isAuthFailed());
  }
  CHECK(r.authToken.isEmpty());
  CHECK_EQ(r.searchResponses, 0);
}

static void testAuthFailed()
{
  const QByteArray xml = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"/></soap:Header><soap:Body><soap:Fault><soap:Code>"
    "<soap:Value>soap:Sender</soap:Value></soap:Code><soap:Reason><soap:Text>authentication failed for [user@example.com]"
    "</soap:Text></soap:Reason><soap:Detail><Error xmlns=\"urn:zimbra\"><Code>account.AUTH_FAILED</Code>"
    "<Trace>t</Trace></Error></soap:Detail></soap:Fault></soap:Body></soap:Envelope>";
  const SoapReply r = SoapReply::parse(xml);
  CHECK(r.isEnvelope);
  CHECK_EQ(r.faults.size(), 1);
  if (r.faults.size() == 1) {
    CHECK(r.faults.at(0).isAuthFailed());
    CHECK(!r.faults.at(0).isAuthGone());
  }
}

static void testAuthResponse()
{
  const QByteArray xml = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"><change token=\"4711\"/></context></soap:Header><soap:Body>"
    "<AuthResponse xmlns=\"urn:zimbraAccount\"><authToken>0_abc123_def456</authToken><lifetime>172800000</lifetime>"
    "<skin>harmony</skin></AuthResponse></soap:Body></soap:Envelope>";
  const SoapReply r = SoapReply::parse(xml);
  CHECK(r.isEnvelope);
  CHECK(r.faults.isEmpty());
  CHECK_EQ(r.authToken, QString("0_abc123_def456"));
  CHECK_EQ(r.changeToken, QString("4711"));
  CHECK(!r.twoFactorRequired);
  CHECK(r.sessionId.isEmpty());
}

static void testTwoFactor()
{
  const QByteArray xml = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"/></soap:Header><soap:Body>"
    "<AuthResponse xmlns=\"urn:zimbraAccount\"><authToken>0_limited</authToken><lifetime>3600000</lifetime>"
    "<twoFactorAuthRequired>true</twoFactorAuthRequired></AuthResponse></soap:Body></soap:Envelope>";
  const SoapReply r = SoapReply::parse(xml);
  CHECK(r.isEnvelope);
  CHECK(r.twoFactorRequired);
}

static void testSearch()
{
  const QByteArray xml = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"><session id=\"1234\">1234</session>"
    "<refresh><version>10.1.9_GA_4655 20250101000000 20250101-0000 FOSS</version><mbx s=\"123\"/>"
    "<folder xmlns=\"urn:zimbraMail\" id=\"1\" name=\"USER_ROOT\"><folder id=\"2\" name=\"Inbox\"/></folder></refresh>"
    "<change token=\"5678\"/></context></soap:Header><soap:Body><BatchResponse xmlns=\"urn:zimbra\">"
    // 1: unread conversations
    "<SearchResponse xmlns=\"urn:zimbraMail\" requestId=\"1\" sortBy=\"dateDesc\" offset=\"0\" more=\"0\">"
    // a single message; markup and the old field separator in the subject
    "<c id=\"-301\" u=\"1\" n=\"1\" f=\"u\" d=\"1795769619000\" sf=\"1795769619000\">"
    "<su>Hello &lt;img src=\"\\\\evil\\x.png\"&gt; \xC2\xA7 5</su><fr>Fragment &amp; text</fr>"
    "<e a=\"alice@example.com\" d=\"Alice\" p=\"Alice &quot;A&quot;\" t=\"f\"/><m id=\"301\" l=\"2\" s=\"1234\" f=\"u\"/></c>"
    // a thread with two senders and two unread messages
    "<c id=\"400\" u=\"2\" n=\"3\" f=\"u\" d=\"1795769600000\" sf=\"1795769600000\"><su>Thread</su><fr>latest</fr>"
    "<e a=\"old@example.com\" d=\"old\" p=\"Old Sender\" t=\"f\"/><e a=\"new@example.com\" d=\"new\" p=\"New Sender\" t=\"f\"/>"
    "<m id=\"401\" l=\"2\"><e a=\"nested@example.com\" p=\"Nested\"/><su>nested subject</su></m><m id=\"402\" l=\"2\"/></c>"
    // no subject, no sender
    "<c id=\"-500\" d=\"1795769500000\"><m id=\"500\"/></c>"
    "</SearchResponse>"
    // 2: appointments
    "<SearchResponse xmlns=\"urn:zimbraMail\" requestId=\"2\" sortBy=\"dateAsc\" offset=\"0\" more=\"0\">"
    "<appt id=\"600\" name=\"Meeting &lt;x&gt;\" loc=\"Room 1\" dur=\"3600000\">"
    "<alarmData nextAlarm=\"1795769000000\" alarmInstStart=\"1795770000000\"><alarm action=\"DISPLAY\"/></alarmData>"
    "<inst s=\"1795770000000\" ridZ=\"20261127T090000Z\"/><inst s=\"1795856400000\"/></appt>"
    "<appt id=\"601\" name=\"No alarm\" dur=\"1800000\"><inst s=\"1795780000000\"/></appt>"
    "</SearchResponse>"
    // 3: tasks (not shown by the notifier, must not disturb anything)
    "<SearchResponse xmlns=\"urn:zimbraMail\" requestId=\"3\" sortBy=\"dateAsc\" offset=\"0\" more=\"0\">"
    "<task id=\"700\" name=\"Task\"><inst dueDate=\"1795770000000\"/></task></SearchResponse>"
    "</BatchResponse></soap:Body></soap:Envelope>";

  const SoapReply r = SoapReply::parse(xml);
  CHECK(r.isEnvelope);
  CHECK(r.faults.isEmpty());
  CHECK_EQ(r.sessionId, QString("1234"));
  CHECK_EQ(r.changeToken, QString("5678"));
  CHECK_EQ(r.serverVersion, QString("10.1.9_GA_4655 20250101000000 20250101-0000 FOSS"));
  CHECK_EQ(r.searchResponses, 3);

  CHECK_EQ(r.conversations.size(), 3);
  if (r.conversations.size() == 3) {
    const SoapConversation &a = r.conversations.at(0);
    CHECK_EQ(a.id, QString("-301"));
    CHECK_EQ(a.date, QString("1795769619000"));
    CHECK_EQ(a.flags, QString("1795769619000"));
    CHECK_EQ(a.firstMessageId, QString("301"));
    CHECK_EQ(a.address, QString("alice@example.com"));
    CHECK_EQ(a.domain, QString("Alice"));
    CHECK_EQ(a.name, QString("Alice \"A\""));
    CHECK_EQ(a.subject, QString::fromUtf8("Hello <img src=\"\\\\evil\\x.png\"> \xC2\xA7 5"));
    CHECK_EQ(a.fragment, QString("Fragment & text"));
    // what the list models do with it before it reaches the rich text renderer
    CHECK(!a.subject.toHtmlEscaped().contains('<'));

    const SoapConversation &b = r.conversations.at(1);
    CHECK_EQ(b.id, QString("400"));
    CHECK_EQ(b.firstMessageId, QString("401"));
    CHECK_EQ(b.address, QString("new@example.com"));   // the most recent sender
    CHECK_EQ(b.name, QString("New Sender"));
    CHECK_EQ(b.domain, QString("new"));
    CHECK_EQ(b.subject, QString("Thread"));            // not the one nested in <m>
    CHECK_EQ(b.fragment, QString("latest"));

    const SoapConversation &c = r.conversations.at(2);
    CHECK_EQ(c.id, QString("-500"));
    CHECK_EQ(c.firstMessageId, QString("500"));
    CHECK(c.subject.isEmpty());
    CHECK(c.address.isEmpty());
  }

  CHECK_EQ(r.appointments.size(), 2);
  if (r.appointments.size() == 2) {
    const SoapAppointment &a = r.appointments.at(0);
    CHECK_EQ(a.id, QString("600"));
    CHECK_EQ(a.name, QString("Meeting <x>"));
    CHECK_EQ(a.location, QString("Room 1"));
    CHECK_EQ(a.duration, QString("3600000"));
    CHECK_EQ(a.instStart, QString("1795770000000"));    // the first <inst> only
    CHECK(a.instDueDate.isEmpty());
    CHECK_EQ(a.alarmInstStart, QString("1795770000000"));
    CHECK_EQ(a.nextAlarm, QString("1795769000000"));

    const SoapAppointment &b = r.appointments.at(1);
    CHECK_EQ(b.id, QString("601"));
    CHECK_EQ(b.instStart, QString("1795780000000"));
    CHECK(b.alarmInstStart.isEmpty());
    CHECK(b.nextAlarm.isEmpty());
  }
  CHECK(r.dismissedIds.isEmpty());
}

static void testBatchWithFault()
{
  const QByteArray xml = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"><change token=\"1\"/></context></soap:Header><soap:Body>"
    "<BatchResponse xmlns=\"urn:zimbra\"><SearchResponse xmlns=\"urn:zimbraMail\" requestId=\"1\"/>"
    "<soap:Fault requestId=\"2\"><soap:Code><soap:Value>soap:Sender</soap:Value></soap:Code><soap:Reason>"
    "<soap:Text>Couldn't parse query</soap:Text></soap:Reason><soap:Detail><Error xmlns=\"urn:zimbra\">"
    "<Code>mail.QUERY_PARSE_ERROR</Code><Trace>t</Trace></Error></soap:Detail></soap:Fault>"
    "<SearchResponse xmlns=\"urn:zimbraMail\" requestId=\"3\"/></BatchResponse></soap:Body></soap:Envelope>";
  const SoapReply r = SoapReply::parse(xml);
  CHECK(r.isEnvelope);
  CHECK_EQ(r.searchResponses, 2);
  CHECK_EQ(r.faults.size(), 1);
  if (r.faults.size() == 1) {
    CHECK_EQ(r.faults.at(0).code, QString("mail.QUERY_PARSE_ERROR"));
    CHECK_EQ(r.faults.at(0).text, QString("Couldn't parse query"));
    CHECK(!r.faults.at(0).isAuthGone());
  }
}

static void testDismiss()
{
  const QByteArray xml = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"/></soap:Header><soap:Body>"
    "<DismissCalendarItemAlarmResponse xmlns=\"urn:zimbraMail\"><appt calItemId=\"600\">"
    "<alarmData nextAlarm=\"1\" alarmInstStart=\"2\"/></appt></DismissCalendarItemAlarmResponse>"
    "</soap:Body></soap:Envelope>";
  const SoapReply r = SoapReply::parse(xml);
  CHECK(r.isEnvelope);
  CHECK_EQ(r.dismissedIds, QStringList() << "600");
  CHECK(r.appointments.isEmpty());   // that <appt> is not a search hit
  CHECK_EQ(r.searchResponses, 0);
}

static void testNotSoap()
{
  // A proxy error page.
  CHECK(!SoapReply::parse("<html><head><title>502 Bad Gateway</title></head><body>x</body></html>").isEnvelope);
  // Not XML at all, and nothing.
  CHECK(!SoapReply::parse("upstream timed out").isEnvelope);
  CHECK(!SoapReply::parse(QByteArray()).isEnvelope);
  // SOAP 1.1 envelope: the notifier always asks in SOAP 1.2.
  CHECK(!SoapReply::parse("<Envelope xmlns=\"http://schemas.xmlsoap.org/soap/envelope/\"><Body/></Envelope>").isEnvelope);
  // A cut-off answer must not look like an empty mailbox.
  const QByteArray cut = QByteArray(kEnvOpen) +
    "<soap:Header><context xmlns=\"urn:zimbra\"/></soap:Header><soap:Body><BatchResponse xmlns=\"urn:zimbra\">"
    "<SearchResponse xmlns=\"urn:zimbraMail\" requestId=\"1\"><c id=\"1\" d=\"2\"><su>abc";
  const SoapReply r = SoapReply::parse(cut);
  CHECK(!r.isEnvelope);
  CHECK(!r.parseError.isEmpty());
}

static void testEntityBomb()
{
  // "Billion laughs": the parser has to refuse instead of expanding it.
  QByteArray xml = "<?xml version=\"1.0\"?><!DOCTYPE lolz [<!ENTITY lol \"lollollollollollollollollollol\">";
  for (int i = 1; i <= 9; ++i) {
    const QByteArray prev = i == 1 ? QByteArray("lol") : "lol" + QByteArray::number(i - 1);
    xml += "<!ENTITY lol" + QByteArray::number(i) + " \"";
    for (int k = 0; k < 10; ++k)
      xml += "&" + prev + ";";
    xml += "\">";
  }
  xml += "]>" + QByteArray(kEnvOpen) + "<soap:Body><AuthResponse xmlns=\"urn:zimbraAccount\">"
         "<authToken>&lol9;</authToken></AuthResponse></soap:Body></soap:Envelope>";
  const SoapReply r = SoapReply::parse(xml);
  CHECK(!r.isEnvelope);
  CHECK(r.authToken.size() < 100000);
}

// The addresses the browser is sent to: the sign-in with our token (double click on
// the tray icon) and the link to one message (no token in it).
static void testWebClientLinks()
{
  CHECK_EQ(webClientSignInPath("abc"), QString("/service/preauth?isredirect=1&authtoken=abc"));
  CHECK_EQ(webClientSignInPath("a+b/c=d&e f"),
           QString("/service/preauth?isredirect=1&authtoken=a%2Bb%2Fc%3Dd%26e%20f"));
  CHECK_EQ(webClientMessageQuery("257"), QString("app=mail&view=list&id=257"));
  // An id from a shared mailbox keeps its account part; nothing in an id can add a
  // parameter of its own.
  CHECK_EQ(webClientMessageQuery("2c1a-77:301"), QString("app=mail&view=list&id=2c1a-77%3A301"));
  CHECK_EQ(webClientMessageQuery("1&redirectURL=https://evil.example/"),
           QString("app=mail&view=list&id=1%26redirectURL%3Dhttps%3A%2F%2Fevil.example%2F"));
}

int main()
{
  testWebClientLinks();
  testFault();
  testAuthFailed();
  testAuthResponse();
  testTwoFactor();
  testSearch();
  testBatchWithFault();
  testDismiss();
  testNotSoap();
  testEntityBomb();
  if (failures == 0)
    qInfo("soapreply: all checks passed");
  else
    qCritical("soapreply: %d check(s) FAILED", failures);
  return failures;
}
