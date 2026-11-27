// Self-test of the password protection (Windows DPAPI wrappers in win.cpp).
#include "../win.h"

#include <QByteArray>
#include <QString>
#include <QTextStream>

static int failures = 0;
static QTextStream out(stdout);

#define CHECK(cond) \
  do { if (!(cond)) { ++failures; out << "FAILED line " << __LINE__ << ": " << #cond << "\n"; } } while (false)

int main()
{
  // Cyrillic and XML special characters, as a real password may have.
  const QByteArray secret = QString::fromUtf8("\xD0\x9F\xD0\xB0\xD1\x80\xD0\xBE\xD0\xBB\xD1\x8C&<\"1>").toUtf8();

  const QByteArray blob = protectForCurrentUser(secret);
  CHECK(!blob.isEmpty());
  CHECK(blob != secret);
  CHECK(!blob.contains(secret));                   // not stored readable
  CHECK(!blob.toBase64().contains(secret.toBase64().left(8)));

  bool ok = false;
  CHECK(unprotectForCurrentUser(blob, &ok) == secret);
  CHECK(ok);

  // The same input encrypts differently every time (random salt inside DPAPI).
  CHECK(protectForCurrentUser(secret) != blob);

  // A damaged blob is refused, not half-decrypted.
  QByteArray damaged = blob;
  damaged[damaged.size() / 2] = char(damaged.at(damaged.size() / 2) ^ 0x55);
  ok = true;
  CHECK(unprotectForCurrentUser(damaged, &ok).isEmpty());
  CHECK(!ok);

  // What the original Zebra (up to 1.0.1) stored (Base64 of the password) is not a valid blob.
  ok = true;
  CHECK(unprotectForCurrentUser(secret.toBase64(), &ok).isEmpty());
  CHECK(!ok);

  ok = true;
  CHECK(unprotectForCurrentUser(QByteArray(), &ok).isEmpty());
  CHECK(!ok);

  out << (failures == 0 ? "secret: all checks passed" : "secret: FAILED") << "\n";
  return failures;
}
