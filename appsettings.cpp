#include "appsettings.h"

#include <QByteArray>
#include <QSettings>
#include <QStringList>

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
}
