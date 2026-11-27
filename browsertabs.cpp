#include "browsertabs.h"

#include <QFileInfo>
#include <QSettings>

#include <windows.h>
#include <uiautomationclient.h>

#include <deque>
#include <utility>
#include <vector>

namespace
{
const CLSID kCUIAutomation = {0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}};
const int kMaxDepth = 14;        // the tab strip lies 4-8 levels below the window
const int kMaxElements = 3000;   // per window
const DWORD kSwitchWaitMs = 600; // for the window title to follow a switched tab

template <typename T> void release(T *&p)
{
  if (p) {
    p->Release();
    p = nullptr;
  }
}

QString windowTitle(HWND hwnd)
{
  wchar_t title[512] = {0};
  GetWindowTextW(hwnd, title, 512);
  return QString::fromWCharArray(title);
}

QString exeName(HWND hwnd)
{
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!process)
    return QString();
  wchar_t path[MAX_PATH];
  DWORD size = MAX_PATH;
  QString name;
  if (QueryFullProcessImageNameW(process, 0, path, &size))
    name = QFileInfo(QString::fromWCharArray(path, int(size))).fileName().toLower();
  CloseHandle(process);
  return name;
}

struct Search {
  QStringList browsers;
  std::vector<HWND> windows;
};

BOOL CALLBACK collectWindow(HWND hwnd, LPARAM data)
{
  Search *search = reinterpret_cast<Search *>(data);
  if (!IsWindowVisible(hwnd) || GetWindowTextLengthW(hwnd) == 0
      || (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
    return TRUE;
  wchar_t cls[64] = {0};
  GetClassNameW(hwnd, cls, 64);
  if (wcscmp(cls, L"Chrome_WidgetWin_1") != 0 && wcscmp(cls, L"MozillaWindowClass") != 0)
    return TRUE;
  if (search->browsers.contains(exeName(hwnd)))   // not the many other Chromium-based programs
    search->windows.push_back(hwnd);
  return TRUE;
}

void bringToFront(HWND hwnd)
{
  if (IsIconic(hwnd))
    ShowWindow(hwnd, SW_RESTORE);
  SetForegroundWindow(hwnd);
}

bool waitForWebClientTitle(HWND hwnd)
{
  const DWORD start = GetTickCount();
  do {
    if (BrowserTabs::isWebClientTitle(windowTitle(hwnd)))
      return true;
    Sleep(50);
  } while (GetTickCount() - start < kSwitchWaitMs);
  return BrowserTabs::isWebClientTitle(windowTitle(hwnd));
}

// Makes the tab the current one: by selecting it, or by its default action (a click).
// Done when the window title has changed to it.
bool switchTo(IUIAutomationElement *tab, HWND hwnd)
{
  IUIAutomationSelectionItemPattern *select = nullptr;
  if (SUCCEEDED(tab->GetCurrentPatternAs(UIA_SelectionItemPatternId, __uuidof(IUIAutomationSelectionItemPattern),
                                         reinterpret_cast<void **>(&select))) && select) {
    const HRESULT hr = select->Select();
    release(select);
    if (SUCCEEDED(hr) && waitForWebClientTitle(hwnd))
      return true;
  }
  IUIAutomationLegacyIAccessiblePattern *legacy = nullptr;
  if (SUCCEEDED(tab->GetCurrentPatternAs(UIA_LegacyIAccessiblePatternId,
                                         __uuidof(IUIAutomationLegacyIAccessiblePattern),
                                         reinterpret_cast<void **>(&legacy))) && legacy) {
    const HRESULT hr = legacy->DoDefaultAction();
    release(legacy);
    if (SUCCEEDED(hr) && waitForWebClientTitle(hwnd))
      return true;
  }
  return false;
}

enum class WindowResult { Switched, NoWebClient, NoTabsSeen };

// Walks the window's own parts breadth-first, without going into pages (documents) or
// into the tabs themselves, and switches to the first tab of the web client.
WindowResult searchWindow(IUIAutomation *uia, IUIAutomationTreeWalker *walker, HWND hwnd)
{
  IUIAutomationElement *root = nullptr;
  if (FAILED(uia->ElementFromHandle(hwnd, &root)) || !root)
    return WindowResult::NoTabsSeen;
  std::deque<std::pair<IUIAutomationElement *, int>> queue;
  queue.push_back({root, 0});
  int visited = 0;
  int tabs = 0;
  bool switched = false;
  while (!queue.empty() && !switched && visited < kMaxElements) {
    IUIAutomationElement *element = queue.front().first;
    const int depth = queue.front().second;
    queue.pop_front();
    ++visited;
    CONTROLTYPEID type = 0;
    element->get_CurrentControlType(&type);
    if (type == UIA_TabItemControlTypeId) {
      ++tabs;
      BSTR name = nullptr;
      if (SUCCEEDED(element->get_CurrentName(&name)) && name) {
        const QString title = QString::fromWCharArray(name, int(SysStringLen(name)));
        SysFreeString(name);
        if (BrowserTabs::isWebClientTitle(title))
          switched = switchTo(element, hwnd);
      }
    } else if (type != UIA_DocumentControlTypeId && depth < kMaxDepth) {
      IUIAutomationElement *child = nullptr;
      walker->GetFirstChildElement(element, &child);
      while (child) {
        queue.push_back({child, depth + 1});
        IUIAutomationElement *next = nullptr;
        walker->GetNextSiblingElement(child, &next);
        child = next;
      }
    }
    element->Release();
  }
  for (auto &rest : queue)
    rest.first->Release();
  if (switched)
    return WindowResult::Switched;
  return tabs > 0 ? WindowResult::NoWebClient : WindowResult::NoTabsSeen;
}

// The program that opens https links ("...\chrome.exe" --single-argument %1).
QString defaultBrowser()
{
  const QString progId = QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\Shell\\"
                                                   "Associations\\UrlAssociations\\https\\UserChoice"),
                                   QSettings::NativeFormat).value(QStringLiteral("ProgId")).toString();
  if (progId.isEmpty() || progId.contains(QLatin1Char('\\')))
    return QString();
  return QSettings(QStringLiteral("HKEY_CLASSES_ROOT\\") + progId + QStringLiteral("\\shell\\open\\command"),
                   QSettings::NativeFormat).value(QStringLiteral("Default")).toString();
}

// The file name of the program at the start of a command line, quoted or not.
QString programOf(const QString &commandLine)
{
  QString line = commandLine.trimmed();
  QString program;
  if (line.startsWith(QLatin1Char('"'))) {
    program = line.mid(1, line.indexOf(QLatin1Char('"'), 1) - 1);
  } else {
    const int exe = line.indexOf(QLatin1String(".exe"), 0, Qt::CaseInsensitive);
    program = exe > 0 ? line.left(exe + 4) : line.section(QLatin1Char(' '), 0, 0);
  }
  return QFileInfo(program).fileName().toLower();
}
}

namespace BrowserTabs
{
bool isWebClientTitle(const QString &title)
{
  // The page title starts with "Zimbra:", in any language of the web client ("Zimbra:
  // Inbox", "Zimbra: Входящие"). A browser may wrap it in words of its own. Chromium
  // (chrome/app/generated_resources.grd and its translations, 2026):
  //   English: the title first: "Zimbra: Inbox (1) - Memory usage - 99.3 MB",
  //            "... - High memory usage - ...", "... - Pinned", "... - Audio playing",
  //            "... - Part of group Work"; only a loading page is "Loading Zimbra: ...".
  //   Russian: the title first or in quotes: 'Вкладка "Zimbra: ..." использует 99,3 МБ
  //            памяти', "Zimbra: ...: воспроизводится аудио"; loading: "Загрузка страницы ...".
  // So the mark counts at the start, right after a quotation mark, or after the words
  // of a loading page.
  static const QString quotes = QStringLiteral("\"'«“„‘‹");
  static const QStringList loading = {QStringLiteral("Loading "),
                                      QStringLiteral("Загрузка "
                                                     "страницы ")};
  const QString text = title.trimmed();
  const QLatin1String mark("Zimbra:");
  for (qsizetype at = text.indexOf(mark); at >= 0; at = text.indexOf(mark, at + 1)) {
    if (at == 0 || quotes.contains(text.at(at - 1)))
      return true;
    for (const QString &words : loading) {
      if (at == words.size() && text.startsWith(words))
        return true;
    }
  }
  return false;
}

QStringList knownBrowsers(const QString &configuredBrowser)
{
  QStringList browsers = {"chrome.exe", "msedge.exe", "browser.exe", "firefox.exe", "opera.exe",
                          "brave.exe", "vivaldi.exe", "chromium.exe"};
  for (const QString &program : {programOf(defaultBrowser()), programOf(configuredBrowser)}) {
    if (program.endsWith(QLatin1String(".exe")) && !browsers.contains(program))
      browsers << program;
  }
  return browsers;
}

Result activateWebClientTab(const QStringList &browsers)
{
  Search search;
  search.browsers = browsers;
  EnumWindows(collectWindow, reinterpret_cast<LPARAM>(&search));
  if (search.windows.empty())
    return Result::NotOpen;

  // The quick case: the web client is the current tab of a window.
  for (HWND hwnd : search.windows) {
    if (isWebClientTitle(windowTitle(hwnd))) {
      bringToFront(hwnd);
      return Result::Activated;
    }
  }

  // Otherwise the tab strips. COM is already set up on this (the GUI) thread; this
  // only makes sure, and undoes what it did itself.
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const bool uninit = SUCCEEDED(com);
  IUIAutomation *uia = nullptr;
  IUIAutomationTreeWalker *walker = nullptr;
  Result result = Result::Unknown;
  if (SUCCEEDED(CoCreateInstance(kCUIAutomation, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation),
                                 reinterpret_cast<void **>(&uia))) && uia
      && SUCCEEDED(uia->get_ControlViewWalker(&walker)) && walker) {
    // A hung browser must not hang the notifier for long.
    IUIAutomation2 *uia2 = nullptr;
    if (SUCCEEDED(uia->QueryInterface(__uuidof(IUIAutomation2), reinterpret_cast<void **>(&uia2))) && uia2) {
      uia2->put_ConnectionTimeout(1000);
      uia2->put_TransactionTimeout(2000);
      release(uia2);
    }
    bool unseen = false;
    result = Result::NotOpen;
    for (HWND hwnd : search.windows) {
      const WindowResult found = searchWindow(uia, walker, hwnd);
      if (found == WindowResult::Switched) {
        bringToFront(hwnd);
        result = Result::Activated;
        break;
      }
      unseen = unseen || found == WindowResult::NoTabsSeen;
    }
    if (result != Result::Activated && unseen)
      result = Result::Unknown;
  }
  release(walker);
  release(uia);
  if (uninit)
    CoUninitialize();
  return result;
}
}
