#ifndef BROWSERTABS_H
#define BROWSERTABS_H

#include <QString>
#include <QStringList>

// Finds a tab of the Zimbra web client among the open browser windows of this desktop
// and brings it to the front. A window's title only names its current tab, so the tab
// strips are read through UI Automation, the accessibility interface of Windows that
// current browsers offer. Only the browser's own window parts are looked at, never
// the pages; nothing is read out of the tabs but their titles.
namespace BrowserTabs
{
enum class Result {
  Activated,  // a web client tab is now the current tab of a window in front
  NotOpen,    // every browser window was looked through: there is none
  Unknown,    // a browser window whose tabs could not be seen (it may hold one)
};

// The name of a tab of the signed-in web client: the page title "Zimbra: Inbox (3)",
// also when the browser wraps it ('Вкладка "Zimbra: ..." использует 99,3 МБ памяти').
// The login page ("Zimbra Web Client Sign In") does not count.
bool isWebClientTitle(const QString &title);

// The browser programs to look for (file names in lower case): the common ones, the
// default program for https links and the one set in the settings (its command line).
QStringList knownBrowsers(const QString &configuredBrowser);

Result activateWebClientTab(const QStringList &browsers);
}

#endif // BROWSERTABS_H
