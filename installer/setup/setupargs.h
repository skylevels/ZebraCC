#ifndef SETUPARGS_H
#define SETUPARGS_H

#include <string>
#include <vector>

// The command line of setup.exe and the command line it gives msiexec.exe, kept apart
// from the calls to Windows so that they can be tested (tests\setup_test.cpp).
namespace Setup
{
enum class Ui { Full, Passive, Quiet };

struct Options
{
  std::wstring server;    // a host name with an optional port, as cleanServer() leaves it
  std::wstring domain;    // a mail domain without "@", as cleanDomain() leaves it
  std::wstring logFile;   // as given
  Ui ui = Ui::Full;
  bool noRestart = false;
  bool uninstall = false;
  bool help = false;
};

enum class Error { None, UnknownSwitch, MissingValue, BadServer, BadDomain, BadLogFile, UninstallWithDefaults };

struct Parsed
{
  Options options;
  Error error = Error::None;   // the first mistake; the rest is read anyway (for /quiet)
  std::wstring culprit;        // the argument it is about
};

// args: without the program name. Switches start with "/" or "-" (also "--"), any case;
// a value follows as the next argument or after "=" or ":" ("/server=mail.example.com").
Parsed parseArguments(const std::vector<std::wstring> &args);

// "https://" in front and "/" at the end are dropped; the name is put in lower case.
// Empty when the text is not a host name (letters of any script, digits, "-", dots)
// with an optional port.
std::wstring cleanServer(const std::wstring &text);

// A mail domain without the "@" in front, in lower case; empty when it is not one.
std::wstring cleanDomain(const std::wstring &text);

// The arguments of msiexec.exe. package: the full path of the .msi; logFile in the
// options must be a full path by now. installed: this very product (same version) is
// installed already: new defaults are then written by a reinstall, which is how
// Windows Installer applies new property values to an installed product.
// No TRANSFORMS: Windows Installer itself applies the embedded language transform that
// matches the system (the package lists its languages), and naming the same transform
// once more makes it fail with 1624 before any window appears.
std::wstring msiexecArguments(const Options &options, const std::wstring &package, bool installed);

// msiexec's exit codes that are not a failure: done, done but a restart is needed or
// started, cancelled by the user.
bool isFailure(long msiexecCode);

std::wstring errorText(const Parsed &parsed, bool russian);
std::wstring helpText(const std::wstring &program, bool russian);
// The message about a failed installation; systemText: Windows' own text for the code.
std::wstring failureText(long msiexecCode, const std::wstring &systemText, bool russian);
}

#endif // SETUPARGS_H
