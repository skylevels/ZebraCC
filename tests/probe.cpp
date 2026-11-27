// Anonymous check of the notifier's transport against a real server:
//
//     probe.exe mail.example.com
//
// Sends a NoOpRequest without credentials through exactly the same request settings
// the notifier uses (soaprequest.cpp) and prints what happened: the TLS parameters,
// the HTTP status and the SOAP fault. A Zimbra server is expected to answer with
// HTTP 500 and the fault service.AUTH_REQUIRED. Exit code 0 means "transport works",
// 2 means the certificate was rejected (the request was then not sent), 1 anything else.
#include "../soapreply.h"
#include "../soaprequest.h"

#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSslCipher>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTextStream>

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  QTextStream out(stdout);
  if (argc < 2) {
    out << "usage: probe <server>\n";
    return 1;
  }

  const bool schannel = QSslSocket::setActiveBackend(QStringLiteral("schannel"));
  out << "TLS backend: " << QSslSocket::activeBackend() << (schannel ? "" : " (schannel NOT available)")
      << ", available: " << QSslSocket::availableBackends().join(", ") << "\n";

  const QUrl url = zimbraServiceUrl(QString::fromLocal8Bit(argv[1]), QStringLiteral("/service/soap/"));
  if (!url.isValid()) {
    out << "invalid server name\n";
    return 1;
  }
  out << "POST " << url.toString() << "\n";

  QNetworkAccessManager nam;
  zimbraHardenManager(&nam);

  const QByteArray body =
    "<Envelope xmlns=\"http://www.w3.org/2003/05/soap-envelope\"><Header><context xmlns=\"urn:zimbra\">"
    "<userAgent name=\"Zebra Notifier\" version=\"probe\"/></context></Header>"
    "<Body><NoOpRequest xmlns=\"urn:zimbraMail\"/></Body></Envelope>";

  int exitCode = 1;
  bool certRejected = false;
  QNetworkReply *reply = nam.post(zimbraSoapRequest(url), body);

  QObject::connect(reply, &QNetworkReply::encrypted, [&]() {
    const QSslConfiguration tls = reply->sslConfiguration();
    const QSslCipher cipher = tls.sessionCipher();
    out << "TLS: " << cipher.protocolString() << " " << cipher.name()
        << ", peer CN " << tls.peerCertificate().subjectInfo(QSslCertificate::CommonName).join(',')
        << ", issuer " << tls.peerCertificate().issuerInfo(QSslCertificate::CommonName).join(',') << "\n";
  });
  QObject::connect(reply, &QNetworkReply::sslErrors, [&](const QList<QSslError> &errors) {
    certRejected = true;
    for (const QSslError &e : errors)
      out << "certificate error: " << e.errorString() << "\n";
    // not ignored: the request must fail
  });
  QObject::connect(reply, &QNetworkReply::finished, [&]() {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray answer = reply->readAll();
    out << "HTTP status: " << status << ", " << answer.size() << " bytes"
        << (reply->error() == QNetworkReply::NoError ? QString() : ", " + reply->errorString()) << "\n";
    if (status == 0) {
      exitCode = certRejected ? 2 : 1;
    } else {
      const SoapReply soap = SoapReply::parse(answer);
      if (!soap.isEnvelope) {
        out << "not a SOAP answer" << (soap.parseError.isEmpty() ? QString() : ": " + soap.parseError) << "\n";
      } else {
        for (const SoapFault &f : soap.faults)
          out << "fault: " << f.code << " - " << f.text << "\n";
        exitCode = (soap.faults.size() == 1 && soap.faults.at(0).isAuthGone()) ? 0 : 1;
      }
    }
    out.flush();
    app.exit(exitCode);
  });

  return app.exec();
}
