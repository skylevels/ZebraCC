// Self-test of the stored-settings decisions (appsettings.cpp), against an INI file:
// the very first start and the move of the old single filter to the two lists.
#include "../appsettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QRegExp>
#include <QSettings>
#include <QTextStream>

static int failures = 0;
static QTextStream out(stdout);

#define CHECK(cond) \
  do { if (!(cond)) { ++failures; out << "FAILED line " << __LINE__ << ": " << #cond << "\n"; } } while (false)

static QByteArray b64(const char *text)
{
  return QByteArray(text).toBase64();   // the way the program stores these values
}

static QString text(QSettings &s, const char *key)
{
  return QString::fromUtf8(QByteArray::fromBase64(s.value(key).toByteArray()));
}

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  const QString file = QDir::temp().filePath("zebra_appsettings_test.ini");

  {
    // A brand new user: first start once, then never again.
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    CHECK(AppSettings::takeFirstRun(s));
    CHECK(!AppSettings::takeFirstRun(s));
  }
  {
    // ... and that survives a restart.
    QSettings s(file, QSettings::IniFormat);
    CHECK(!AppSettings::takeFirstRun(s));
  }
  {
    // An upgrade from an older version: a server is stored, so its choices stay.
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    s.setValue("URL", b64("mail.example.ru"));
    CHECK(!AppSettings::takeFirstRun(s));
    CHECK(s.contains("DefaultsApplied"));
  }
  {
    // Only a login stored (the server field left empty): still an upgrade.
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    s.setValue("Account", b64("user@example.ru"));
    CHECK(!AppSettings::takeFirstRun(s));
  }
  {
    // Old filter in white-list mode goes to the white list.
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    s.setValue("RX", b64("@example.ru"));
    s.setValue("stateRX", b64("true"));
    CHECK(AppSettings::migrateSenderFilter(s));
    CHECK(text(s, "RXWhite") == "@example.ru");
    CHECK(!s.contains("RXBlack"));
    CHECK(!s.contains("RX"));
    CHECK(!s.contains("stateRX"));
    CHECK(!AppSettings::migrateSenderFilter(s));   // nothing left to move
    CHECK(text(s, "RXWhite") == "@example.ru");
  }
  {
    // Black-list mode goes to the black list.
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    s.setValue("RX", b64("noreply@|news@"));
    s.setValue("stateRX", b64("false"));
    CHECK(AppSettings::migrateSenderFilter(s));
    CHECK(text(s, "RXBlack") == "noreply@|news@");
    CHECK(!s.contains("RXWhite"));
  }
  {
    // No mode stored: it was a black list (the default of the old versions).
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    s.setValue("RX", b64("spam@"));
    CHECK(AppSettings::migrateSenderFilter(s));
    CHECK(text(s, "RXBlack") == "spam@");
  }
  {
    // A list set in the new version is not overwritten by a stale old value.
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    s.setValue("RXBlack", b64("new@"));
    s.setValue("RX", b64("old@"));
    CHECK(AppSettings::migrateSenderFilter(s));
    CHECK(text(s, "RXBlack") == "new@");
    CHECK(!s.contains("RX"));
  }
  {
    // Cyrillic and regex characters come through unchanged.
    QFile::remove(file);
    QSettings s(file, QSettings::IniFormat);
    const QByteArray pattern = QString::fromUtf8("рассылка|^news\\.").toUtf8();
    s.setValue("RX", pattern.toBase64());
    CHECK(AppSettings::migrateSenderFilter(s));
    CHECK(QByteArray::fromBase64(s.value("RXBlack").toByteArray()) == pattern);
  }

  // A filter field: one expression, or one per line.
  {
    using AppSettings::senderFilterPattern;
    CHECK(senderFilterPattern("").isEmpty());
    CHECK(senderFilterPattern(" \n \n").isEmpty());
    CHECK(senderFilterPattern("noreply@|news@") == "noreply@|news@");     // one line: as it is
    CHECK(senderFilterPattern("  @example.ru \n") == "@example.ru");
    CHECK(senderFilterPattern("@a.ru\n\n  boss@b.ru  \n") == "(?:@a.ru)|(?:boss@b.ru)");
    // A stray "|" at a line end (e.g. "To black list" after a line break) would match all.
    CHECK(senderFilterPattern("noreply@|\n|news@") == "(?:noreply@)|(?:news@)");
    CHECK(senderFilterPattern("|") .isEmpty());
    CHECK(senderFilterPattern("a\\|") == "a\\|");                         // an escaped "|" stays

    // The way the program matches (zebra.cpp): QRegExp, RegExp2 syntax, case-sensitive.
    QRegExp lines(senderFilterPattern("@a.ru\nboss@b.ru"), Qt::CaseSensitive, QRegExp::RegExp2);
    CHECK(lines.isValid());
    CHECK(lines.indexIn("ivanov@a.ru") >= 0);
    CHECK(lines.indexIn("boss@b.ru") >= 0);
    CHECK(lines.indexIn("clerk@b.ru") < 0);
    QRegExp broken(senderFilterPattern("@a.ru\n(news"), Qt::CaseSensitive, QRegExp::RegExp2);
    CHECK(!broken.isValid());                                              // shown in red, not used
  }

  QFile::remove(file);
  out << (failures == 0 ? "appsettings: all checks passed" : "appsettings: FAILED") << "\n";
  return failures;
}
