// Checks that every text the program shows has a Russian translation in the .qm that
// is built into it. lupdate is not needed: the texts are collected from the sources.
//
//     i18n_test <zebra_ru_RU.qm> <file>[=<Context>] ...
//
// For each file every translate("Context", "text") call is checked, and when a context
// is given after "=", every tr("text") call too (tr() takes the class name as context).
// Pass the .cpp files with their class names and the ui_*.h files that uic generates
// from the forms (those use translate() with the form's name).
#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QTextStream>
#include <QTranslator>

namespace
{
QTextStream out(stdout);

// The contents of a C string literal (without the quotes).
QString unescape(const QString &literal)
{
  const QByteArray in = literal.toUtf8();
  QByteArray res;
  for (int i = 0; i < in.size(); ++i) {
    const char ch = in.at(i);
    if (ch != '\\' || i + 1 >= in.size()) {
      res += ch;
      continue;
    }
    const char n = in.at(++i);
    switch (n) {
      case 'n': res += '\n'; break;
      case 't': res += '\t'; break;
      case 'r': res += '\r'; break;
      default:
        if (n >= '0' && n <= '7') {          // octal, as uic writes non-ASCII bytes
          int v = n - '0';
          for (int k = 0; k < 2 && i + 1 < in.size() && in.at(i + 1) >= '0' && in.at(i + 1) <= '7'; ++k)
            v = v * 8 + (in.at(++i) - '0');
          res += char(v);
        } else {
          res += n;                           // \" \\ \' and anything else
        }
    }
  }
  return QString::fromUtf8(res);
}

struct Text {
  QString context;
  QString text;
  QString file;
};

QList<Text> collect(const QString &file, const QString &trContext)
{
  QList<Text> found;
  QFile f(file);
  if (!f.open(QIODevice::ReadOnly)) {
    out << "cannot read " << file << "\n";
    return found;
  }
  QString code = QString::fromUtf8(f.readAll());
  code.remove(QRegularExpression(R"(/\*.*?\*/)", QRegularExpression::DotMatchesEverythingOption));
  code.remove(QRegularExpression(R"(//[^\n]*)"));

  // re( ... )re: the patterns themselves contain )" which would end a plain raw string.
  const QRegularExpression call(R"re(\b(tr|translate)\(\s*(?:"([^"]*)"\s*,\s*)?((?:"(?:[^"\\]|\\.)*"\s*)+))re");
  const QRegularExpression literal(R"re("((?:[^"\\]|\\.)*)")re");
  auto calls = call.globalMatch(code);
  while (calls.hasNext()) {
    const QRegularExpressionMatch m = calls.next();
    const bool isTr = m.captured(1) == QLatin1String("tr");
    const QString context = isTr ? trContext : m.captured(2);
    if (context.isEmpty())
      continue;
    QString text;
    auto parts = literal.globalMatch(m.captured(3));
    while (parts.hasNext())
      text += unescape(parts.next().captured(1));
    found.append({context, text, file});
  }
  return found;
}
}

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  if (argc < 3) {
    out << "usage: i18n_test <file.qm> <file>[=<Context>] ...\n";
    return 1;
  }

  QTranslator translator;
  if (!translator.load(QString::fromLocal8Bit(argv[1]))) {
    out << "cannot load " << argv[1] << "\n";
    return 1;
  }

  // Not real messages: the empty text and the pass-through format.
  const QStringList notMessages = {"", "%1"};

  int missing = 0;
  int checked = 0;
  QSet<QString> seen;
  for (int i = 2; i < argc; ++i) {
    const QString arg = QString::fromLocal8Bit(argv[i]);
    const int eq = arg.lastIndexOf('=');
    const QString file = eq > 1 ? arg.left(eq) : arg;   // "C:\..." has no '=' anyway
    const QString context = eq > 1 ? arg.mid(eq + 1) : QString();
    for (const Text &t : collect(file, context)) {
      const QString key = t.context + '\x1' + t.text;
      if (seen.contains(key) || notMessages.contains(t.text))
        continue;
      seen.insert(key);
      ++checked;
      if (translator.translate(t.context.toUtf8().constData(), t.text.toUtf8().constData()).isEmpty()) {
        ++missing;
        out << "NO TRANSLATION [" << t.context << "] " << t.text << "   (" << t.file << ")\n";
      }
    }
  }
  out << "i18n: " << checked << " texts checked, " << missing << " without a translation\n";

  // Windows shows at most 255 characters in a tray notification and 127 in a tooltip.
  const QString stop = translator.translate("Zebra",
    "The server did not accept the login or password. After %1 failed attempts in a row Zebra has "
    "stopped signing in, so that the account does not get locked. Check the login and enter the "
    "password again in Settings: mail checking will resume.");
  const QString tip = translator.translate("Zebra",
    "Sign-in stopped: the server did not accept the login or password");
  out << "stop notification: " << stop.size() << " characters, tooltip: " << tip.size() << " characters\n";
  if (stop.isEmpty() || stop.size() > 255 || tip.isEmpty() || tip.size() > 127) {
    out << "the notification texts are missing or too long for Windows\n";
    ++missing;
  }
  out.flush();
  return missing;
}
