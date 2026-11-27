#include "appsettings.h"

#include <QByteArray>
#include <QSettings>
#include <QStringList>
#include <QUrl>

namespace AppSettings
{
bool takeFirstRun(QSettings &store)
{
  if (store.contains(QStringLiteral("DefaultsApplied")))
    return false;
  const bool fresh = !store.contains(QStringLiteral("URL")) && !store.contains(QStringLiteral("Account"));
  store.setValue(QStringLiteral("DefaultsApplied"), 1);
  return fresh;
}

bool migrateSenderFilter(QSettings &store)
{
  if (!store.contains(QStringLiteral("RX")))
    return false;
  // Both are stored Base64-encoded; the filter text is moved as it is.
  const QVariant text = store.value(QStringLiteral("RX"));
  const QByteArray mode = QByteArray::fromBase64(
                            store.value(QStringLiteral("stateRX"), QByteArray("false").toBase64()).toByteArray());
  const QString target = mode == "true" ? QStringLiteral("RXWhite") : QStringLiteral("RXBlack");
  if (!store.contains(target))
    store.setValue(target, text);
  store.remove(QStringLiteral("RX"));
  store.remove(QStringLiteral("stateRX"));
  return true;
}

QString senderFilterPattern(const QString &fieldText)
{
  QStringList lines;
  for (const QString &raw : fieldText.split(QLatin1Char('\n'))) {
    QString line = raw.trimmed();
    while (line.startsWith(QLatin1Char('|')))
      line = line.mid(1).trimmed();
    while (line.endsWith(QLatin1Char('|')) && !line.endsWith(QLatin1String("\\|")))
      line = line.chopped(1).trimmed();
    if (!line.isEmpty())
      lines << line;
  }
  if (lines.size() == 1)
    return lines.first();
  for (QString &line : lines)
    line = QStringLiteral("(?:") + line + QLatin1Char(')');
  return lines.join(QLatin1Char('|'));
}

const char kMachineKey[] = "HKEY_LOCAL_MACHINE\\SOFTWARE\\Skylevels\\Zebra";

InstallDefaults readInstallDefaults(QSettings &machine)
{
  InstallDefaults defaults;
  defaults.server = cleanServerName(machine.value(QStringLiteral("DefaultServer")).toString());
  defaults.domain = cleanMailDomain(machine.value(QStringLiteral("DefaultDomain")).toString());
  return defaults;
}

QString cleanServerName(const QString &text)
{
  QString host = text.trimmed();
  if (host.startsWith(QLatin1String("https://"), Qt::CaseInsensitive))
    host = host.mid(8);
  while (host.endsWith(QLatin1Char('/')))
    host.chop(1);
  if (host.isEmpty())
    return QString();
  // The rule of the field itself (zimbraServiceUrl): a host and an optional port.
  const QUrl url(QStringLiteral("https://") + host, QUrl::StrictMode);
  if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() || !url.path().isEmpty()
      || url.hasQuery() || url.hasFragment())
    return QString();
  return url.authority();   // the host in lower case, ":port" when there is one
}

QString cleanMailDomain(const QString &text)
{
  QString domain = text.trimmed();
  if (domain.startsWith(QLatin1Char('@')))
    domain = domain.mid(1);
  if (domain.isEmpty() || domain.size() > 253)
    return QString();
  // Labels of letters (any script), digits and "-", joined with dots.
  for (const QString &label : domain.split(QLatin1Char('.'))) {
    if (label.isEmpty() || label.startsWith(QLatin1Char('-')) || label.endsWith(QLatin1Char('-')))
      return QString();
    for (const QChar c : label) {
      if (!c.isLetterOrNumber() && c != QLatin1Char('-'))
        return QString();
    }
  }
  return domain.toLower();
}

QString loginTemplate(const QString &domain)
{
  return domain.isEmpty() ? QString() : QLatin1Char('@') + domain;
}

bool loginHasUserName(const QString &login)
{
  const QString text = login.trimmed();
  return !text.isEmpty() && !text.startsWith(QLatin1Char('@'));
}
}
