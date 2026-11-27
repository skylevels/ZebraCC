#ifndef SOAPREQUEST_H
#define SOAPREQUEST_H

#include <QNetworkRequest>
#include <QUrl>

class QNetworkAccessManager;

// https://<server><path>, or an invalid URL when "server" is anything but a host
// name with an optional port (no scheme, user name, path or query of its own).
QUrl zimbraServiceUrl(const QString &server, const QString &path);

// The one place where the rules for talking to the mail server live:
// HTTPS only, TLS 1.2+, certificate and host name always verified, no redirects,
// no cookies, no HTTP/2, no compression, 30 s timeout.
QNetworkRequest zimbraSoapRequest(const QUrl &url);

// Settings of the access manager that go with zimbraSoapRequest().
void zimbraHardenManager(QNetworkAccessManager *manager);

// The path that signs the browser in with our token and opens the mailbox (only for a
// double click on the tray icon). The token is good for one use (Zimbra 8.7.11+), and
// the browser gets a new sign-in cookie: Zimbra tabs already open there sign out.
QString webClientSignInPath(const QString &authToken);

// The web client's link to one message (the query part of https://<server>/?...),
// opened the usual way: folders on the left,
// the message in the reading pane (Zimbra 10.1 ZmMailApp._handleLoadLaunch: "view=list"
// searches "item:<id>" and selects the first result). The list then holds just that
// message. "view=msg" would show it alone on the whole page. "app=mail" is needed:
// without it the web client picks the application by the view, and only the mail
// views "msg" and "compose" are registered for that.
QString webClientMessageQuery(const QString &messageId);

#endif // SOAPREQUEST_H
