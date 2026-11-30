Zebra · Зебра
=============

[Русский](README.md) · **English**

Zebra (ZebraTray) is a Windows tray icon for Zimbra mail: unread messages, meeting
reminders, and a click to sign in to the web mail.

Installation
------------

The installers are in [Releases](https://github.com/skylevels/ZebraCC/releases):

- `ZebraTray-1.0.2-x64-setup.exe`: an installer with simple command-line switches;
- `ZebraTray-1.0.2-x64.msi`: a Windows Installer package for group policies and deployment tools.

Both contain the same program. Both install it for all users into `C:\Program Files\ZebraTray`
(administrator rights are needed), add a Start menu shortcut, and upgrade an earlier version
installed by either of them. Windows 10 (1809 or later) or Windows 11, x64, is required.

The installers are not digitally signed, so SmartScreen may warn about an unknown publisher:
"More info" → "Run anyway".

### Default server and domain

An administrator can set the server and the mail domain for every user of the PC at install
time. A new user then finds the server already filled in, and the login field holds `@domain`
with the cursor in front of it: only the user name and the password are left to type.

```
ZebraTray-1.0.2-x64-setup.exe /server mail.example.com /domain example.com
```

| Switch | What it does |
|---|---|
| `/server <name>` | mail server, for example `mail.example.com`; add a port after a colon if needed |
| `/domain <domain>` | mail domain, for example `example.com`: the login field shows `@example.com` |
| `/quiet` | no windows (run as administrator) |
| `/passive` | progress bar only |
| `/norestart` | do not restart Windows |
| `/log <file>` | write a Windows Installer log |
| `/uninstall` | remove Zebra |
| `/?` | help |

Switches may also start with a dash and take their value after `=`: `-server=mail.example.com`.
On a wrong switch or value the installer installs nothing and exits with code 1639.
Otherwise it returns the exit code of msiexec: 0 is done, 3010 means a restart is needed,
1602 means cancelled.

For the MSI, the same values are the properties `SERVER` and `DOMAIN`:

```
msiexec /i ZebraTray-1.0.2-x64.msi SERVER=mail.example.com DOMAIN=example.com /qn
```

The values go to `HKEY_LOCAL_MACHINE\SOFTWARE\Skylevels\Zebra` (string values `DefaultServer`
and `DefaultDomain`). A group policy can set them as well, without any installer. They only
fill the empty fields of the settings: what the user saves is what counts. An upgrade without
these switches keeps the values; uninstalling the program removes them. To change them for the
same version that is already installed, run setup.exe again with the new switches. With
msiexec, add `REINSTALL=ALL`.

### Installer language

The installer speaks Russian and English. Windows Installer itself picks the language from
the language settings of the system, the same way for setup.exe and the MSI: Russian windows
on a Russian Windows, English ones elsewhere. There is no need to give `TRANSFORMS`.

Version 1.0.2
-------------

- Fixed `setup.exe`: in 1.0.1 it did not start on a Russian Windows (error 1624, the installer
  language was passed twice). The MSI package of 1.0.1 did not have this bug.
- When an installation fails, `setup.exe` shows the error code and text instead of closing
  silently.
- The program itself is unchanged, except for the version number.

Version 1.0.1
-------------

- `setup.exe` with the `/server` and `/domain` switches, and the MSI package with the `SERVER`
  and `DOMAIN` properties. Both are in Russian and English.
- Default server and domain for every user of the PC. The login field is filled in as
  `@domain`, with the cursor in front of the domain. A login without a user name is neither
  saved nor sent to the server, so it uses up no sign-in attempts.
- The version of the program is shown in the properties of `zebra.exe`.

Version 1.0.0
-------------

A fork of the original Zebra 1.0.1 (`deepbadger/Zebra`), updated for Zimbra 10.1.x. The fork
numbers its versions anew, starting with 1.0.0. How it differs from the original program:

- TLS 1.2+ only, with mandatory certificate verification. The "ignore SSL errors" switch is gone.
- Ported to Qt 6.12. TLS is done by Windows itself (Schannel); no OpenSSL is needed.
- The password is stored encrypted (Windows DPAPI); the old stored value is converted at start.
- The text of messages is never interpreted as HTML: the lists are drawn as plain text.
- After the server rejects the sign-in three times, the program stops contacting it and
  remembers that across restarts. To resume checking mail, enter the password in the settings again.
- One copy per Windows user, terminal servers included. Starting it again shows a notice from
  the copy that is already running.
- A new design in the Windows 11 style: light and dark themes following the Windows setting, the
  system accent color, switches instead of check boxes, new tray icons (the color shows the state:
  green is all fine, an envelope is new mail, red is an error or a stopped sign-in, grey is
  no connection, a blue bell is a reminder).
- Two sender filters: a white list (when set, only mail from matching senders is shown) and a
  black list (matching senders are hidden, even from the white list). Each field shows three
  lines. You can write one expression per line: the lines work as alternatives joined with "|".

Security details: [SECURITY-AUDIT.en.md](SECURITY-AUDIT.en.md).

Authors and license
-------------------

- Original program: Dmitry Ermolenko, 2012–2019 ([deepbadger/Zebra](https://github.com/deepbadger/Zebra)).
- Fork: Skylevels, 2026 ([skylevels/ZebraCC](https://github.com/skylevels/ZebraCC)), with the help
  of Claude (an AI assistant by Anthropic).

License: GNU GPL version 2 ([LICENSE](LICENSE)), as the original program has had since its first
commit. A derived program must be distributed under the same terms. Qt 6 is used under the
GPL v2 (Qt modules are available under the LGPL v3, GPL v2 and GPL v3). The build puts the
license text next to `zebra.exe` (`LICENSE.txt`).

Copyright © 2012-2019 Dmitry Ermolenko, © 2026 Skylevels.

Requirements: Windows 10 (1809 or later) or Windows 11, x64.

Building
--------

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-qt6.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1 -Deploy
```

The first command installs Qt 6.12.1 and MinGW 15.1 into `C:\Qt` once (175 MB from
`download.qt.io`; nothing is registered in the system). The second one builds the program and
collects a ready folder in `dist\ZebraTray`.

Installers:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-wix.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build-setup.ps1
```

`setup-wix.ps1` installs WiX Toolset 3.14.1 into `C:\Qt\Tools\wix314` once (the archive from
GitHub is checked against its SHA-256). `build-setup.ps1` builds the program, the package
`build\msi\ZebraTray-<version>-x64.msi` (done by `tools\build-msi.ps1`) and
`build\setup\ZebraTray-<version>-x64-setup.exe`. The version number lives in one place: `version.h`.

Tests
-----

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\test.ps1 -Render -Server mail.example.com
```

Self-tests of the parser of Zimbra answers, the web client links, the counter of failed
sign-ins, the first start, the move of the old filter and the parsing of the filter fields,
the defaults from the registry, the setup.exe switches, the password encryption and the
completeness of the translation. `-Render` draws every window in the light and the dark theme
into `build\screens`. `-Server` makes one anonymous request to the server through the program's
own transport, without signing in.

Diagnostics
-----------

Set the environment variable `ZEBRA_LOG` to a file name, and the program writes the TLS
parameters, HTTP codes, Zimbra error codes and counters there. The log holds no passwords,
tokens or message text.

It also shows how the program ended. A normal exit (the "Quit" menu item, the end of the Windows
session) writes the line `quitting`. A crash writes `crashed`: the exception code, the module and
the offset in it. If the module is `zebra.exe`, `nm -C -n zebra.exe` (from MinGW) names the
function: the last one with an address not above `0x140000000` + offset. The symbol table needed
for that is kept in `zebra.exe`. Opening the web client is logged as `opening the web client`,
and the server and domain set for the PC as `defaults of this PC`.

Translation and icons
---------------------

The source of the translation is `zebra_ru_RU.ts`, edited by hand (lupdate from this Qt
package does not start without the Qt Quick module). `tools\test.ps1` rebuilds the `.qm` and
checks that every text of the code and the forms has a translation.

The icons are `icons\*.svg`. The program icon `zebra.ico` is made from `icons\tray-ok.svg`
with `tools\makeico` (`makeico.exe icons\tray-ok.svg zebra.ico`).
