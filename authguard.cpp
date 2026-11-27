#include "authguard.h"

#include <QSettings>
#include <QString>

namespace
{
const char kFailuresKey[] = "AuthFailures";
const char kFailedAtKey[] = "AuthFailedAt";
}

AuthGuard::AuthGuard(QSettings *store) : m_store(store)
{
  m_failures = qBound(0, m_store->value(kFailuresKey, 0).toInt(), int(MaxFailures));
  m_failedAt = m_store->value(kFailedAtKey, "0").toString().toLongLong();
}

bool AuthGuard::mayAttempt(qint64 nowMs, qint64 pauseMs) const
{
  if (stopped())
    return false;
  if (m_failures == 0)
    return true;
  const qint64 since = nowMs - m_failedAt;
  // A negative value means the clock was set back: do not wait for it to catch up.
  return since < 0 || since >= pauseMs;
}

void AuthGuard::recordFailure(qint64 nowMs)
{
  if (m_failures < MaxFailures)
    m_failures++;
  m_failedAt = nowMs;
  m_store->setValue(kFailuresKey, m_failures);
  m_store->setValue(kFailedAtKey, QString::number(m_failedAt));
  m_store->sync();
}

void AuthGuard::reset()
{
  if (m_failures == 0 && !m_store->contains(kFailuresKey) && !m_store->contains(kFailedAtKey))
    return;
  m_failures = 0;
  m_failedAt = 0;
  m_store->remove(kFailuresKey);
  m_store->remove(kFailedAtKey);
  m_store->sync();
}
