#include "soaprequest.h"
#include "version.h"

#include <QNetworkAccessManager>
#include <QNetworkProxyFactory>
#include <QSslConfiguration>
#include <QSslSocket>

namespace
{
const char kUserAgent[] = "ZebraTray/" ZEBRA_VERSION;
const int kTransferTimeoutMs = 30000;
}

QUrl zimbraServiceUrl(const QString &server, const QString &path)
{
  const QString host = server.trimmed();
  if (host.isEmpty())
    return QUrl();
  QUrl url(QStringLiteral("https://") + host, QUrl::StrictMode);
  if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty()
      || !(url.path().isEmpty() || url.path() == QLatin1String("/"))
      || url.hasQuery() || url.hasFragment())
    return QUrl();
  url.setPath(path);
  return url;
}

QNetworkRequest zimbraSoapRequest(const QUrl &url)
{
  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::ContentTypeHeader, QByteArray("application/soap+xml; charset=utf-8"));
  request.setHeader(QNetworkRequest::UserAgentHeader, QByteArray(kUserAgent));
  // Plain answers only: no decompressors in the path of server data.
  request.setRawHeader("Accept-Encoding", "identity");
  request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
  // The password and the auth token go only to the host from the settings:
  // a redirect is treated as an error, never followed.
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
  request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  // The auth token travels in the SOAP header; cookies are neither stored nor sent,
  // otherwise the server could start demanding a CSRF token.
  request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
  request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
  request.setTransferTimeout(kTransferTimeoutMs);

  // TLS 1.2 or newer with full certificate and host name verification. There is no
  // way to switch this off: on a certificate error the request is not sent at all.
  QSslConfiguration tls = request.sslConfiguration();
  tls.setProtocol(QSsl::TlsV1_2OrLater);
  tls.setPeerVerifyMode(QSslSocket::VerifyPeer);
  request.setSslConfiguration(tls);
  return request;
}

void zimbraHardenManager(QNetworkAccessManager *manager)
{
  // As before: the mail server is reached directly, system proxy settings are not used.
  QNetworkProxyFactory::setUseSystemConfiguration(false);
  manager->setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
}

QString webClientSignInPath(const QString &authToken)
{
  // Encoded, the token cannot break up into extra browser options or parameters.
  return QStringLiteral("/service/preauth?isredirect=1&authtoken=")
         + QString::fromLatin1(QUrl::toPercentEncoding(authToken));
}

QString webClientMessageQuery(const QString &messageId)
{
  // The id comes from the server. Encoded, it stays one value and cannot add
  // parameters of its own.
  return QStringLiteral("app=mail&view=list&id=") + QString::fromLatin1(QUrl::toPercentEncoding(messageId));
}
