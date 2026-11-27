// Self-test of the command line of setup.exe (installer\setup\setupargs.cpp): what is
// accepted, what is refused, and what msiexec.exe gets. Built by tools\test.ps1 with g++.
#include "../installer/setup/setupargs.h"

#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

using namespace Setup;

static int failures = 0;

#define CHECK(cond) \
  do { if (!(cond)) { ++failures; std::printf("FAILED line %d: %s\n", __LINE__, #cond); } } while (false)

static Parsed parse(std::initializer_list<const wchar_t *> args)
{
  std::vector<std::wstring> list;
  for (const wchar_t *arg : args)
    list.emplace_back(arg);
  return parseArguments(list);
}

static const std::wstring kPackage = L"C:\\Temp\\ZebraSetup-1\\ZebraTray-1.0.1-x64.msi";

int main()
{
  {
    // As in the task: /server name /domain name.
    const Parsed p = parse({L"/server", L"mail.example.com", L"/domain", L"example.com"});
    CHECK(p.error == Error::None);
    CHECK(p.options.server == L"mail.example.com");
    CHECK(p.options.domain == L"example.com");
    CHECK(p.options.ui == Ui::Full);
    CHECK(!p.options.help && !p.options.uninstall && !p.options.noRestart);
    CHECK(msiexecArguments(p.options, kPackage, false, L"")
          == L"/i \"" + kPackage + L"\" SERVER=\"mail.example.com\" DOMAIN=\"example.com\"");
    CHECK(msiexecArguments(p.options, kPackage, false, L":1049")
          == L"/i \"" + kPackage + L"\" SERVER=\"mail.example.com\" DOMAIN=\"example.com\" TRANSFORMS=\":1049\"");
  }
  {
    // Other spellings: "-", "--", "=", ":", any case, a URL, "@" in front of the domain.
    const Parsed p = parse({L"-SERVER=https://Mail.Example.com/", L"--domain:@Example.COM", L"/QUIET", L"/norestart",
                            L"/log", L"C:\\logs\\zebra.log"});
    CHECK(p.error == Error::None);
    CHECK(p.options.server == L"mail.example.com");
    CHECK(p.options.domain == L"example.com");
    CHECK(p.options.ui == Ui::Quiet);
    CHECK(p.options.noRestart);
    CHECK(p.options.logFile == L"C:\\logs\\zebra.log");
    CHECK(msiexecArguments(p.options, kPackage, false, L":1049")
          == L"/i \"" + kPackage + L"\" /qn /norestart /l*v \"C:\\logs\\zebra.log\" SERVER=\"mail.example.com\" "
             L"DOMAIN=\"example.com\" TRANSFORMS=\":1049\"");
  }
  {
    // msiexec's own spellings of a log and of the interface levels.
    const Parsed p = parse({L"/passive", L"/l*v", L"C:\\x.log", L"/server:mail.example.com:8443"});
    CHECK(p.error == Error::None);
    CHECK(p.options.ui == Ui::Passive);
    CHECK(p.options.logFile == L"C:\\x.log");
    CHECK(p.options.server == L"mail.example.com:8443");
    CHECK(parse({L"/quiet", L"/passive"}).options.ui == Ui::Quiet);    // the quieter one wins
    CHECK(parse({L"/passive", L"/qn"}).options.ui == Ui::Quiet);
    CHECK(parse({L"/s"}).options.ui == Ui::Quiet);
    CHECK(parse({L"/?"}).options.help);
    CHECK(parse({L"-h"}).options.help);
    CHECK(parse({}).error == Error::None);                            // no parameters: a plain installation
    CHECK(msiexecArguments(parse({}).options, kPackage, false, L"") == L"/i \"" + kPackage + L"\"");
  }
  {
    // The same product installed already: the new values are written by a reinstall,
    // and the language stays the one it was installed with.
    const Parsed p = parse({L"/server", L"mail.example.com", L"/quiet"});
    CHECK(msiexecArguments(p.options, kPackage, true, L":1049")
          == L"/i \"" + kPackage + L"\" /qn SERVER=\"mail.example.com\" REINSTALL=ALL");
    CHECK(msiexecArguments(parse({L"/quiet"}).options, kPackage, true, L":1049") == L"/i \"" + kPackage + L"\" /qn");
  }
  {
    // Removal.
    const Parsed p = parse({L"/uninstall", L"/quiet", L"/log=C:\\u.log"});
    CHECK(p.error == Error::None);
    CHECK(msiexecArguments(p.options, kPackage, true, L":1049")
          == L"/x \"" + kPackage + L"\" /qn /l*v \"C:\\u.log\"");
    CHECK(parse({L"/x"}).options.uninstall);
  }
  {
    // Mistakes: nothing is run, and the mistake is named.
    Parsed p = parse({L"/server"});
    CHECK(p.error == Error::MissingValue && p.culprit == L"/server");
    p = parse({L"/server", L"/quiet"});                     // a switch is not a value
    CHECK(p.error == Error::MissingValue);
    CHECK(p.options.ui == Ui::Quiet);                       // read on: no message boxes then
    p = parse({L"/server", L"http://mail.example.com", L"/quiet"});
    CHECK(p.error == Error::BadServer && p.culprit == L"http://mail.example.com");
    CHECK(p.options.ui == Ui::Quiet);
    p = parse({L"/domain", L"user@example.com"});
    CHECK(p.error == Error::BadDomain && p.culprit == L"user@example.com");
    p = parse({L"/servr", L"mail.example.com"});
    CHECK(p.error == Error::UnknownSwitch && p.culprit == L"/servr");
    p = parse({L"mail.example.com"});
    CHECK(p.error == Error::UnknownSwitch);
    p = parse({L"/uninstall", L"/server", L"mail.example.com"});
    CHECK(p.error == Error::UninstallWithDefaults);
    p = parse({L"/log", L"C:\\logs\\"});                    // a final backslash would eat msiexec's quote
    CHECK(p.error == Error::BadLogFile);
    p = parse({L"/log", L"a\"b.log"});
    CHECK(p.error == Error::BadLogFile);
    CHECK(!errorText(parse({L"/servr"}), true).empty() && !errorText(parse({L"/servr"}), false).empty());
    CHECK(errorText(parse({}), false).empty());
    CHECK(helpText(L"setup.exe", true).find(L"/server") != std::wstring::npos);
    CHECK(helpText(L"setup.exe", false).find(L"/domain") != std::wstring::npos);
  }
  {
    // Server names: a host and an optional port; nothing that could add to msiexec's line.
    CHECK(cleanServer(L"mail.example.com") == L"mail.example.com");
    CHECK(cleanServer(L"  MAIL.example.com  ") == L"mail.example.com");
    CHECK(cleanServer(L"https://mail.example.com") == L"mail.example.com");
    CHECK(cleanServer(L"mail.example.com:08443") == L"mail.example.com:8443");
    CHECK(cleanServer(L"192.168.10.5") == L"192.168.10.5");
    CHECK(cleanServer(L"\u041F\u043E\u0447\u0442\u0430.\u0420\u0424") == L"\u043F\u043E\u0447\u0442\u0430.\u0440\u0444");
    CHECK(cleanServer(L"").empty());
    CHECK(cleanServer(L"http://mail.example.com").empty());
    CHECK(cleanServer(L"mail.example.com/owa").empty());
    CHECK(cleanServer(L"user@mail.example.com").empty());
    CHECK(cleanServer(L"mail example.com").empty());
    CHECK(cleanServer(L"mail.example.com:0").empty());
    CHECK(cleanServer(L"mail.example.com:65536").empty());
    CHECK(cleanServer(L"mail.example.com:").empty());
    CHECK(cleanServer(L"mail.example.com:https").empty());
    CHECK(cleanServer(L"-mail.example.com").empty());
    CHECK(cleanServer(L"mail..example.com").empty());
    CHECK(cleanServer(L"mail.example.com\" /x \"").empty());
    CHECK(cleanServer(L"mail.example.com REINSTALL=ALL").empty());

    CHECK(cleanDomain(L"example.com") == L"example.com");
    CHECK(cleanDomain(L"@Example.com") == L"example.com");
    CHECK(cleanDomain(L"\u043F\u0440\u0438\u043C\u0435\u0440.\u0440\u0444") == L"\u043F\u0440\u0438\u043C\u0435\u0440.\u0440\u0444");
    CHECK(cleanDomain(L"").empty());
    CHECK(cleanDomain(L"@").empty());
    CHECK(cleanDomain(L"user@example.com").empty());
    CHECK(cleanDomain(L"example_com").empty());
    CHECK(cleanDomain(L"example.com:25").empty());
    CHECK(cleanDomain(L"example.com.").empty());
    CHECK(cleanDomain(std::wstring(254, L'a')).empty());
  }

  std::printf("%s\n", failures == 0 ? "setup: all checks passed" : "setup: FAILED");
  return failures;
}
