#include "setupargs.h"

#include <cwchar>
#include <windows.h>

namespace Setup
{
namespace
{
std::wstring trimmed(const std::wstring &text)
{
  const auto space = [](wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; };
  size_t begin = 0;
  size_t end = text.size();
  while (begin < end && space(text[begin]))
    ++begin;
  while (end > begin && space(text[end - 1]))
    --end;
  return text.substr(begin, end - begin);
}

std::wstring lower(std::wstring text)
{
  if (!text.empty())
    CharLowerBuffW(&text[0], DWORD(text.size()));   // Unicode-aware, not locale-bound
  return text;
}

// Labels of letters (any script), digits and "-", joined with dots: a DNS name.
bool isDomainName(const std::wstring &name)
{
  if (name.empty() || name.size() > 253)
    return false;
  size_t start = 0;
  for (;;) {
    const size_t dot = name.find(L'.', start);
    const std::wstring label = name.substr(start, dot == std::wstring::npos ? std::wstring::npos : dot - start);
    if (label.empty() || label.size() > 63 || label.front() == L'-' || label.back() == L'-')
      return false;
    for (const wchar_t c : label) {
      if (c != L'-' && !IsCharAlphaNumericW(c))
        return false;
    }
    if (dot == std::wstring::npos)
      return true;
    start = dot + 1;
  }
}

bool looksLikeSwitch(const std::wstring &arg)
{
  return arg.size() > 1 && (arg[0] == L'/' || arg[0] == L'-');
}

// "l", "log", and msiexec's own "l*v", "lv" and the like.
bool isLogSwitch(const std::wstring &name)
{
  if (name == L"log")
    return true;
  return !name.empty() && name[0] == L'l' && name.find_first_not_of(L"liwearucmopvx*+!", 1) == std::wstring::npos;
}

std::wstring format(const wchar_t *pattern, const std::wstring &value)
{
  std::wstring text = pattern;
  const size_t at = text.find(L"%1");
  if (at != std::wstring::npos)
    text.replace(at, 2, value);
  return text;
}
}

std::wstring cleanServer(const std::wstring &text)
{
  std::wstring host = trimmed(text);
  if (lower(host.substr(0, 8)) == L"https://")
    host.erase(0, 8);
  while (!host.empty() && host.back() == L'/')
    host.pop_back();
  std::wstring port;
  const size_t colon = host.find(L':');
  if (colon != std::wstring::npos) {
    const std::wstring digits = host.substr(colon + 1);
    host.erase(colon);
    if (digits.empty() || digits.size() > 5)
      return std::wstring();
    unsigned long number = 0;
    for (const wchar_t c : digits) {
      if (c < L'0' || c > L'9')
        return std::wstring();
      number = number * 10 + unsigned(c - L'0');
    }
    if (number < 1 || number > 65535)
      return std::wstring();
    port = L":" + std::to_wstring(number);
  }
  if (!isDomainName(host))
    return std::wstring();
  return lower(host) + port;
}

std::wstring cleanDomain(const std::wstring &text)
{
  std::wstring domain = trimmed(text);
  if (!domain.empty() && domain[0] == L'@')
    domain.erase(0, 1);
  return isDomainName(domain) ? lower(domain) : std::wstring();
}

Parsed parseArguments(const std::vector<std::wstring> &args)
{
  Parsed parsed;
  Options &options = parsed.options;
  const auto fail = [&parsed](Error error, const std::wstring &culprit) {
    if (parsed.error == Error::None) {
      parsed.error = error;
      parsed.culprit = culprit;
    }
  };
  bool defaultsGiven = false;

  for (size_t i = 0; i < args.size(); ++i) {
    const std::wstring &arg = args[i];
    if (!looksLikeSwitch(arg)) {
      fail(Error::UnknownSwitch, arg);
      continue;
    }
    std::wstring name = arg.substr(arg.compare(0, 2, L"--") == 0 ? 2 : 1);
    std::wstring value;
    bool hasValue = false;
    const size_t separator = name.find_first_of(L"=:");
    if (separator != std::wstring::npos) {
      value = name.substr(separator + 1);
      name.erase(separator);
      hasValue = true;
    }
    name = lower(name);
    const auto takeValue = [&]() {
      if (!hasValue && i + 1 < args.size() && !looksLikeSwitch(args[i + 1])) {
        value = args[++i];
        hasValue = true;
      }
      if (!hasValue)
        fail(Error::MissingValue, arg);
      return hasValue;
    };

    if (name == L"server") {
      defaultsGiven = true;
      if (takeValue()) {
        options.server = cleanServer(value);
        if (options.server.empty())
          fail(Error::BadServer, value);
      }
    } else if (name == L"domain") {
      defaultsGiven = true;
      if (takeValue()) {
        options.domain = cleanDomain(value);
        if (options.domain.empty())
          fail(Error::BadDomain, value);
      }
    } else if (isLogSwitch(name)) {
      if (takeValue()) {
        options.logFile = trimmed(value);
        // msiexec would read a quote after a final backslash as part of the name.
        if (options.logFile.empty() || options.logFile.find(L'"') != std::wstring::npos
            || options.logFile.back() == L'\\' || options.logFile.back() == L'/')
          fail(Error::BadLogFile, value);
      }
    } else if (name == L"quiet" || name == L"q" || name == L"qn" || name == L"silent" || name == L"s"
               || name == L"verysilent") {
      options.ui = Ui::Quiet;
    } else if (name == L"passive" || name == L"qb") {
      if (options.ui != Ui::Quiet)   // the quieter one wins
        options.ui = Ui::Passive;
    } else if (name == L"norestart") {
      options.noRestart = true;
    } else if (name == L"uninstall" || name == L"x" || name == L"remove") {
      options.uninstall = true;
    } else if (name == L"?" || name == L"h" || name == L"help") {
      options.help = true;
    } else {
      fail(Error::UnknownSwitch, arg);
    }
  }
  if (options.uninstall && defaultsGiven)
    fail(Error::UninstallWithDefaults, L"/uninstall");
  return parsed;
}

std::wstring msiexecArguments(const Options &options, const std::wstring &package, bool installed)
{
  // The values have been checked: no quotes or spaces in them.
  std::wstring args = (options.uninstall ? L"/x \"" : L"/i \"") + package + L"\"";
  if (options.ui == Ui::Quiet)
    args += L" /qn";
  else if (options.ui == Ui::Passive)
    args += L" /passive";
  if (options.noRestart)
    args += L" /norestart";
  if (!options.logFile.empty())
    args += L" /l*v \"" + options.logFile + L"\"";
  if (options.uninstall)
    return args;
  if (!options.server.empty())
    args += L" SERVER=\"" + options.server + L"\"";
  if (!options.domain.empty())
    args += L" DOMAIN=\"" + options.domain + L"\"";
  if (installed && (!options.server.empty() || !options.domain.empty()))
    args += L" REINSTALL=ALL";
  return args;
}

bool isFailure(long msiexecCode)
{
  return msiexecCode != ERROR_SUCCESS && msiexecCode != ERROR_INSTALL_USEREXIT
         && msiexecCode != ERROR_SUCCESS_REBOOT_REQUIRED && msiexecCode != ERROR_SUCCESS_REBOOT_INITIATED;
}

std::wstring failureText(long msiexecCode, const std::wstring &systemText, bool russian)
{
  const std::wstring code = std::to_wstring(msiexecCode);
  std::wstring text = format(russian ? L"Установка не выполнена, код %1." : L"The installation failed, code %1.", code);
  if (!systemText.empty())
    text += L"\n" + systemText;
  text += russian ? L"\n\nДля установки нужны права администратора компьютера. Чтобы узнать подробности, "
                    L"запустите установщик ещё раз с ключом /log <файл> и посмотрите журнал."
                  : L"\n\nThe installation needs administrator rights on this computer. For details, run "
                    L"the installer again with /log <file> and look at the log.";
  return text;
}

std::wstring errorText(const Parsed &parsed, bool russian)
{
  switch (parsed.error) {
  case Error::None:
    return std::wstring();
  case Error::UnknownSwitch:
    return format(russian ? L"Неизвестный параметр: %1" : L"Unknown parameter: %1", parsed.culprit);
  case Error::MissingValue:
    return format(russian ? L"Нет значения после %1" : L"No value after %1", parsed.culprit);
  case Error::BadServer:
    return format(russian ? L"Это не имя сервера: %1\nУкажите имя (и порт, если нужен), например "
                            L"mail.example.com. Зебра всегда подключается по HTTPS."
                          : L"Not a server name: %1\nGive the name (and the port if needed), for example "
                            L"mail.example.com. Zebra always connects over HTTPS.",
                  parsed.culprit);
  case Error::BadDomain:
    return format(russian ? L"Это не почтовый домен: %1\nНапример: example.com"
                          : L"Not a mail domain: %1\nFor example: example.com",
                  parsed.culprit);
  case Error::BadLogFile:
    return format(russian ? L"Это не имя файла журнала: %1" : L"Not a log file name: %1", parsed.culprit);
  case Error::UninstallWithDefaults:
    return russian ? L"/uninstall нельзя сочетать с /server и /domain."
                   : L"/uninstall cannot be combined with /server or /domain.";
  }
  return std::wstring();
}

std::wstring helpText(const std::wstring &program, bool russian)
{
  if (russian)
    return program + L" [/server <имя>] [/domain <домен>] [/quiet | /passive] [/norestart] [/log <файл>]\n"
           + program + L" /uninstall [/quiet | /passive] [/log <файл>]\n\n"
           L"/server <имя>\tсервер почты для всех пользователей компьютера, например mail.example.com\n"
           L"/domain <домен>\tпочтовый домен: в поле логина будет «@домен», останется вписать имя пользователя\n"
           L"/quiet\tбез окон (запускать от имени администратора)\n"
           L"/passive\tтолько индикатор хода установки\n"
           L"/norestart\tне перезагружать Windows\n"
           L"/log <файл>\tзаписать журнал установщика Windows\n"
           L"/uninstall\tудалить Зебру\n\n"
           L"Сервер и домен записываются в HKEY_LOCAL_MACHINE\\SOFTWARE\\Skylevels\\Zebra и заполняют только "
           L"пустые поля в настройках. При обновлении без этих параметров они сохраняются.";
  return program + L" [/server <name>] [/domain <domain>] [/quiet | /passive] [/norestart] [/log <file>]\n"
         + program + L" /uninstall [/quiet | /passive] [/log <file>]\n\n"
         L"/server <name>\tmail server for every user of this PC, for example mail.example.com\n"
         L"/domain <domain>\tmail domain: the login field shows \"@domain\", only the user name is left to type\n"
         L"/quiet\tno windows (run as administrator)\n"
         L"/passive\tprogress bar only\n"
         L"/norestart\tdo not restart Windows\n"
         L"/log <file>\twrite a Windows Installer log\n"
         L"/uninstall\tremove Zebra\n\n"
         L"The server and the domain go to HKEY_LOCAL_MACHINE\\SOFTWARE\\Skylevels\\Zebra and fill only the "
         L"empty fields of the settings. An upgrade without these parameters keeps them.";
}
}
