// Self-test of AuthGuard: three rejected sign-ins stop the notifier, a restart does
// not give new attempts or shorten the pause, entering the password anew lifts the stop.
#include "../authguard.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTextStream>

static int failures = 0;
static QTextStream out(stdout);

#define CHECK(cond) \
  do { if (!(cond)) { ++failures; out << "FAILED line " << __LINE__ << ": " << #cond << "\n"; } } while (false)

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  const QString file = QDir::temp().filePath("zebra_authguard_test.ini");
  QFile::remove(file);

  const qint64 minute = 60 * 1000;
  const qint64 pause = 48 * 1000;       // 80 % of a 60 s polling interval
  qint64 now = 1795769619000;           // any fixed moment

  {
    // First run of the program: nothing recorded yet.
    QSettings store(file, QSettings::IniFormat);
    AuthGuard guard(&store);
    CHECK(guard.failures() == 0);
    CHECK(!guard.stopped());
    CHECK(guard.mayAttempt(now, pause));

    guard.recordFailure(now);                          // wrong password, attempt 1
    CHECK(guard.failures() == 1);
    CHECK(!guard.stopped());
    CHECK(!guard.mayAttempt(now + 1000, pause));       // not right away
    CHECK(!guard.mayAttempt(now + pause - 1, pause));
    CHECK(guard.mayAttempt(now + pause, pause));       // after the pause
  }

  {
    // The program is restarted five seconds later: the count and the pause are still there.
    QSettings store(file, QSettings::IniFormat);
    AuthGuard guard(&store);
    CHECK(guard.failures() == 1);
    CHECK(!guard.mayAttempt(now + 5000, pause));
    CHECK(guard.mayAttempt(now + minute, pause));

    now += minute;
    guard.recordFailure(now);                          // attempt 2
    CHECK(guard.failures() == 2);
    CHECK(!guard.stopped());
  }

  {
    // Another restart, the third rejection: stopped.
    QSettings store(file, QSettings::IniFormat);
    AuthGuard guard(&store);
    CHECK(guard.failures() == 2);
    now += minute;
    CHECK(guard.mayAttempt(now, pause));
    guard.recordFailure(now);                          // attempt 3
    CHECK(guard.failures() == 3);
    CHECK(guard.stopped());
    CHECK(!guard.mayAttempt(now + 10 * minute, pause));
    CHECK(!guard.mayAttempt(now + 365LL * 24 * 60 * minute, pause));   // not even a year later
  }

  {
    // Restarted while stopped: still stopped, no attempts at all.
    QSettings store(file, QSettings::IniFormat);
    AuthGuard guard(&store);
    CHECK(guard.stopped());
    CHECK(!guard.mayAttempt(now + 24 * 60 * minute, pause));

    // A fourth rejection cannot happen, but the count must not run away if it did.
    guard.recordFailure(now + minute);
    CHECK(guard.failures() == 3);

    // The password is entered anew in the settings.
    guard.reset();
    CHECK(!guard.stopped());
    CHECK(guard.failures() == 0);
    CHECK(guard.mayAttempt(now + minute, pause));      // at once, no pause
    CHECK(!store.contains("AuthFailures"));
    CHECK(!store.contains("AuthFailedAt"));
  }

  {
    // And that survives a restart as well.
    QSettings store(file, QSettings::IniFormat);
    AuthGuard guard(&store);
    CHECK(guard.failures() == 0);

    // Two rejections, then the password is accepted: the slate is clean.
    guard.recordFailure(now);
    guard.recordFailure(now + minute);
    CHECK(guard.failures() == 2);
    guard.recordSuccess();
    CHECK(guard.failures() == 0);
    CHECK(guard.mayAttempt(now + minute + 1, pause));
  }

  {
    // The clock was set back after a rejection: do not wait for it to catch up.
    QSettings store(file, QSettings::IniFormat);
    AuthGuard guard(&store);
    guard.recordFailure(now);
    CHECK(guard.mayAttempt(now - 10 * minute, pause));
    guard.reset();
  }

  {
    // Garbage in the store does not break the guard or unlock it by accident.
    QSettings store(file, QSettings::IniFormat);
    store.setValue("AuthFailures", 99);
    store.setValue("AuthFailedAt", "not a number");
    AuthGuard big(&store);
    CHECK(big.stopped());
    CHECK(big.failures() == 3);
    store.setValue("AuthFailures", -5);
    AuthGuard negative(&store);
    CHECK(!negative.stopped());
    CHECK(negative.failures() == 0);
  }

  QFile::remove(file);
  out << (failures == 0 ? "authguard: all checks passed" : "authguard: FAILED") << "\n";
  return failures;
}
