#ifndef AUTHGUARD_H
#define AUTHGUARD_H

#include <QtGlobal>

class QSettings;

// Keeps count of the sign-ins the mail server has rejected and decides whether the
// notifier may try again.
//
// The count and the time of the last rejection are written to the settings store at
// once, so they survive a restart of the program: three wrong-password attempts are
// three attempts in total, not three per start. After MaxFailures rejections in a row
// the guard is "stopped" and stays so until reset() - which the program calls when
// the password has been entered anew - or until a sign-in succeeds.
class AuthGuard
{
public:
  static const int MaxFailures = 3;

  explicit AuthGuard(QSettings *store);

  int failures() const { return m_failures; }
  bool stopped() const { return m_failures >= MaxFailures; }

  // May a sign-in be attempted at nowMs? Never while stopped. After a rejection only
  // when pauseMs has passed since it - a pause that a restart does not shorten.
  bool mayAttempt(qint64 nowMs, qint64 pauseMs) const;

  void recordFailure(qint64 nowMs);
  void recordSuccess() { reset(); }
  void reset();

private:
  QSettings *m_store;
  int m_failures = 0;
  qint64 m_failedAt = 0;
};

#endif // AUTHGUARD_H
