// Self-test of browsertabs.cpp: which tab titles count as the web client and which
// browser programs are looked for.
//
//     browsertabs_test           the checks
//     browsertabs_test --live    also look for a web client tab in the open browser
//                                windows now and bring it to the front (by hand only)
#include "../browsertabs.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTextStream>

static int failures = 0;
static QTextStream out(stdout);

#define CHECK(cond) \
  do { if (!(cond)) { ++failures; out << "FAILED line " << __LINE__ << ": " << #cond << "\n"; } } while (false)

int main(int argc, char *argv[])
{
  QCoreApplication app(argc, argv);
  using namespace BrowserTabs;

  CHECK(isWebClientTitle("Zimbra: Inbox"));
  CHECK(isWebClientTitle(QString::fromUtf8("Zimbra: Входящие (3)")));
  CHECK(isWebClientTitle(QString::fromUtf8("Zimbra: Входящие (3) - Chromium")));   // a window title
  CHECK(!isWebClientTitle("Zimbra Web Client Sign In"));                              // the login page
  CHECK(!isWebClientTitle(QString::fromUtf8("Вход в веб-клиент Zimbra")));
  CHECK(!isWebClientTitle("Zimbra Collaboration Suite - Wikipedia"));
  CHECK(!isWebClientTitle(""));
  // Tab names as Chromium gives them through UI Automation (seen on Chromium-Gost,
  // 27.11.2026): the page title wrapped in the browser's own words.
  CHECK(isWebClientTitle(QString::fromUtf8("Вкладка \"Zimbra: Входящие (1)\" использует 99,3 МБ памяти")));
  CHECK(isWebClientTitle("Zimbra: Inbox (1) - Memory usage - 99.3 MB"));
  CHECK(isWebClientTitle(QString::fromUtf8("Вкладка «Zimbra: Входящие» использует 80 МБ памяти")));
  CHECK(!isWebClientTitle(QString::fromUtf8("Вкладка \"Вход в веб-клиент Zimbra\" использует 20 МБ памяти")));
  CHECK(!isWebClientTitle(QString::fromUtf8("Вкладка \"Other page\" использует 22,7 МБ памяти")));
  CHECK(!isWebClientTitle(QString::fromUtf8("Почта Zimbra: настройка клиента")));   // an article, not the client

  // English: Chromium's own words follow the title (generated_resources.grd), the English
  // web client's folder names are English.
  CHECK(isWebClientTitle("Zimbra: Inbox (1) - Memory usage - 99.3 MB"));
  CHECK(isWebClientTitle("Zimbra: Inbox (1) - High memory usage - 1.2 GB"));
  CHECK(isWebClientTitle("Zimbra: Inbox - Pinned"));
  CHECK(isWebClientTitle("Zimbra: Inbox - Audio playing"));
  CHECK(isWebClientTitle("Zimbra: Inbox - Part of group Work"));
  CHECK(isWebClientTitle("Zimbra: Inbox - Network error"));
  CHECK(isWebClientTitle("Zimbra: Compose - Part of unnamed group"));
  CHECK(isWebClientTitle("Zimbra: Inbox (2) - Chromium"));                           // a window title
  CHECK(isWebClientTitle("Zimbra: Inbox (2) - Google Chrome"));
  CHECK(isWebClientTitle("Zimbra: Inbox (2) — Mozilla Firefox"));
  CHECK(isWebClientTitle("Loading Zimbra: Inbox"));                                   // still loading
  CHECK(!isWebClientTitle("Zimbra Web Client Sign In - Memory usage - 20 MB"));       // the login page
  CHECK(!isWebClientTitle("Loading Zimbra Web Client Sign In"));
  CHECK(!isWebClientTitle("How to set up Zimbra: a guide - Memory usage - 30 MB"));
  CHECK(!isWebClientTitle("Other page - Memory usage - 22.7 MB"));

  // Russian, the other forms Chromium uses.
  CHECK(isWebClientTitle(QString::fromUtf8("Вкладка \"Zimbra: Входящие\" закреплена")));
  CHECK(isWebClientTitle(QString::fromUtf8("Zimbra: Входящие: воспроизводится аудио")));
  CHECK(isWebClientTitle(QString::fromUtf8("\"Zimbra: Входящие\" – элемент группы \"Работа\"")));
  CHECK(isWebClientTitle(QString::fromUtf8("Загрузка страницы Zimbra: Входящие…")));
  CHECK(!isWebClientTitle(QString::fromUtf8("Загрузка страницы Вход в веб-клиент Zimbra…")));

  const QStringList common = knownBrowsers("");
  CHECK(common.contains("chrome.exe"));
  CHECK(common.contains("firefox.exe"));
  CHECK(knownBrowsers("\"C:\\Program Files\\Some Browser\\SomeBrowser.exe\" --app=$mail_server$")
        .contains("somebrowser.exe"));
  CHECK(knownBrowsers("C:\\Tools\\bar.EXE -k $mail_server$").contains("bar.exe"));
  CHECK(!knownBrowsers("not a program").contains("not"));

  if (argc > 1 && QString::fromLocal8Bit(argv[1]) == "--live") {
    out << "browsers looked for: " << common.join(' ') << "\n";
    QElapsedTimer timer;
    timer.start();
    const Result result = activateWebClientTab(common);
    out << "live: " << (result == Result::Activated ? "activated" : result == Result::NotOpen ? "not open" : "unknown")
        << " in " << timer.elapsed() << " ms\n";
  }

  out << (failures == 0 ? "browsertabs: all checks passed" : "browsertabs: FAILED") << "\n";
  return failures;
}
