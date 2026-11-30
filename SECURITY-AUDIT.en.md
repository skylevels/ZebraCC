# ZebraTray security audit

[Русский](SECURITY-AUDIT.md) · **English**

Date: 27.11.2026. The subject was the original Zebra 1.0.1 (commit `f3a82a9` in `deepbadger/Zebra`).
References such as `zebra.cpp:1073` point to lines of that very commit.
The "Status" column describes the code after the fixes (fork version 1.0.2, Qt 6.12.1).

## In short

Version 1.0.1 had four serious problems, each of which let an outsider get at the password or
at the Windows account:

1. The server certificate was **not verified** by default (the "ignore SSL errors" box was ticked).
2. The text of a message (sender, subject, beginning of the message) was put into HTML without
   escaping. A message with an `<img>` tag made the program open the path given in it, a network
   path included, without the user doing anything.
3. The password was kept in the registry in Base64, that is, practically in plain text.
4. The sign-in token was put into the browser's command line without encoding.

All four are fixed. Below is the full list, how it was checked, and what is left.

## How it was checked

- All of the source code was read (≈2,500 lines of C++, three forms, project files).
- Compared with the sources of Zimbra 10.1.21 (`Zimbra/zm-mailbox`, tag `10.1.21`): `PreAuthServlet`,
  `SoapEngine`, `ZimbraSoapContext`, `AuthProvider`, `Auth`, `SenderList`, `DocumentHandler`, `LC`.
- Self-tests in `tests/` (run with `tools\test.ps1`), built with the same Qt 6.12.1 as the program:
  - `soapreply_test`: parsing of Zimbra answers, damaged ones and "billion laughs" included;
  - `secret_test`: encryption of the password (DPAPI);
  - `authguard_test`: the counter of rejected sign-ins and how it survives a restart;
  - `appsettings_test`: the first start, the move of the old filter, the default server and
    domain from the registry;
  - `setup_test`: the switches of `setup.exe` and the msiexec command line made of them;
  - `screens`: every window in the light and the dark theme as pictures, including a list with
    a message full of markup;
  - `probe`: one anonymous request to the server through the program's own transport.
- `probe` was run against a production Zimbra 10.1.21 server and against the public test site `badssl.com`.

What was **not** done: signing in with an account (only the user enters the password into the
program), checks of network (UNC) paths against a live SMB server, dynamic analysis of the old
1.0.1 build (there is none, and nothing to build it with: Qt 5 with QtXmlPatterns and OpenSSL
1.1.1 are out of support).

## Findings

| # | Severity | Issue | Status |
|---|---|---|---|
| 1 | High | The server certificate is not verified by default | Fixed, checked |
| 2 | High | HTML injection from a message: opening any path, spoofed content | Fixed, checked |
| 3 | High | The password in the registry in Base64 | Fixed, checked |
| 4 | High (together with #1) | The sign-in token in the browser's command line without encoding | Fixed |
| 5 | Medium | Login and password put into XML without escaping, wrong request length | Fixed |
| 6 | Medium | Home-made HTTP parsing without size limits | Replaced |
| 7 | Medium | Qt 5, QtXmlPatterns, OpenSSL 1.x out of support | Replaced |
| 8 | Medium | Password and token in the debug output | Fixed |
| 9 | Medium | A link without TLS opens by itself (the About window) | Removed |
| 10 | Low | Autorun path without quotes | Fixed |
| 11 | Low | The translation file is taken from the current directory | Fixed |
| 12 | Low | Labels with outside text are shown as rich text | Fixed |
| 13 | Medium | The counter of failed sign-ins lives only until a restart | Fixed, checked by a test |
| 14 | Low | Every sign-in opens a new SOAP session on the server | Fixed |

### 1. The server certificate is not verified (high)

`zebra.ui:292-299`: the "ignore SSL errors" box, ticked by default.
`zebra.cpp:1070-1077`: with the box ticked, `socket->ignoreSslErrors()` is called.

Anyone who can get between the computer and the server (someone else's Wi-Fi, DNS or ARP
spoofing) presents their own certificate and receives the user's password in the sign-in
request, the token and the mail. If Zimbra checks passwords against Active Directory, that is
the domain password.

**Done.** The box and all the logic of skipping errors are removed; the `SSL` value is erased from
the registry. The transport rules are gathered in one place (`soaprequest.cpp`): HTTPS only,
TLS 1.2 or newer, the certificate and the host name are always verified, no redirects, cookies,
HTTP/2 or compression. TLS is done by Windows itself (Schannel); no OpenSSL is shipped.

**Checked** (`probe`, 27.11.2026): self-signed, expired and revoked certificates, an untrusted root
and a wrong host name are rejected; servers with only TLS 1.0 and only TLS 1.1 are rejected; in
these cases no HTTP request is sent. The production server was accepted over TLS 1.2
(`ECDHE-ECDSA-AES128-GCM-SHA256`, a Let's Encrypt certificate).

### 2. HTML injection from a message (high)

`messmodel.cpp:41-59`, `apptmodel.cpp:321-324`: the sender's name and address, the subject, the
beginning of the message, the name and the place of a meeting are put into HTML as they are.
`tabledelegate.cpp:61` and `:130` hand that string to Qt's rich text engine.

A sender only has to send a message (or a meeting invitation) with a tag in the subject:

- `<img src="\\someone-elses-server\share\x.png">`: Qt opens the file at that path. For a network
  path Windows itself tries NTLM authentication with the foreign server, that is, it hands it a
  hash of the domain password for cracking or relaying.
- Any markup in the list: fake rows, links, "system" messages.
- Nested tables and huge sizes to hang the program.

The window does not have to be opened: the row heights are recalculated at every poll of the server.

**Done.** The lists of messages and reminders no longer use the rich text engine at all: the
models return plain strings (`listroles.h`), and the rows are drawn directly with
`QPainter::drawText` (`tabledelegate.cpp`). HTML from a message has nowhere to be interpreted, so
escaping in the models is no longer needed either.

**Checked:**
- `screens`: the "New messages" window and the reminders window show tags from the subject, the
  sender's name and the beginning of the message literally, as text (pictures in `build\screens`);
- on an intermediate version, where HTML was still built, a control run showed that with the old
  way of measuring rows Qt requests the picture from the message subject even if the window has
  never been shown; a plain `QTextBrowser` loads both `<img>` and a table background.

The check used a local file under Qt 6.12.1. I did not check a network path or the old build on
Qt 5: the conclusion about them comes from the Qt code, the mechanism is the same.

### 3. The password in the registry in Base64 (high)

`zebra.cpp:609`, `:695`: `HKCU\Software\BadgerSoftware\ZebraTray\Password`.

The password can be read by any program running as the user, and by anyone who gets a copy of
the profile or a backup of `NTUSER.DAT`.

**Done.** The password is encrypted with Windows DPAPI (`CryptProtectData`) and kept in
`PasswordDP`. It can be decrypted only by the same user on the same computer. The old `Password`
value is converted and removed at the first start. If decryption fails (the profile was moved),
the settings window opens.

**Checked** (`secret_test`): encryption and decryption, refusal of damaged data and of the old
format. The migration was checked with a made-up password (27.11.2026): a `Password` value in the
1.0.1 format was put into the registry; after the program started only `PasswordDP` was left, it
decrypts back to the same password, and without the application's "salt" decryption fails.

A limit: DPAPI does not protect against malware already running as the same user. No way of
storing a password that the program must be able to use without a human can protect against that.

### 4. The sign-in token in the browser's command line (high together with #1)

`zebra.cpp:497-545`, `:555`. If the "Browser" field uses `$mail_server$` (the example from the
tooltip: `chrome.exe --app=$mail_server$`), the address with the token is put into a string that
is then split into arguments at spaces and ` -`. The token comes from the server. With certificate
verification off, an outsider can send it, and a token with spaces turns into extra browser
switches. Chrome has switches that start arbitrary programs.

**Done.** The token is encoded (`QUrl::toPercentEncoding`), so no space can get into an argument;
spoofing of the server's answer is closed by #1. The command line is no longer written to the
debug output.

**Done later (27.11.2026): the program's token is handed to the browser only on a double click
on the tray icon and on the "Open in browser" item of its menu** (as you decided). There, sign-in
through `/service/preauth?authtoken=...` (`webClientSignInPath`) remains, with the same limits:
the token is encoded and good for one use, but it is visible in the browser's command line and in
its history. If the mail is already open in a browser tab, the browser switches to that tab
instead of signing in (`browsertabs.cpp`). Tabs are found through UI Automation, but only in the
windows of known browsers and of the default browser, and only among the parts of the browser's
own window: the search does not go into the pages. Only the names of the tabs are read; they are
not logged or stored. The only action on a tab is to select it. Checked on 27.11.2026 on
Chromium-Gost with a temporary profile and a real tab of the production Zimbra server under a
test user. The double click was simulated with a shell message to the icon of a test program with
the same code. A background tab was found and selected in 45–50 ms, also with the window
minimized. Chromium names a tab not by the page title but by a phrase around it
(«Вкладка "Zimbra: Входящие (1)" использует 99,3 МБ памяти», that is, "Tab ... uses 99.3 MB of
memory"); the search allows for that. The English interface of Chromium puts the title first
("Zimbra: Inbox (3) - Memory usage - 18.4 MB"; the forms come from `generated_resources.grd` and
the Russian translation). This was checked on Chromium-Gost with `--lang=en-US`: a background tab
was found in 51 ms.
Not checked: whether the browser window comes to the front on the user's computer when the
program runs in a RemoteApp session: the RDP client decides that. All other ways of opening the
mail pass no token. Why: sign-in through `/service/preauth?authtoken=...` wrote a new token into
the browser's cookie. Checked on the production server: a new Zimbra tab opens, the tab that was
already open signs out, and the new one signs out on any click. According to the Zimbra 10.1.21
sources (`PreAuthServlet`), the server gives the browser a copy of the token with a new number and
puts it into a cookie shared by all tabs. That the sign-out in the old tab kills the new one as
well is a conclusion from the behavior, not checked in the sources. Now the browser opens the
plain address `https://<server>/` (a message: `/?app=mail&view=list&id=<number>`,
`webClientMessageQuery` in `soaprequest.cpp`) and works in its own session. If the browser has not
signed in to the mail, Zimbra shows the sign-in page and opens the same message after signing in:
`login.jsp` keeps the parameters of the address. As a side effect the token is no longer visible
in the browser's command line and does not get into its history.

**Opening one message (an improvement).** For `view=list&id=`, the Zimbra 10.1.21 web client
searches for `item:<number>` and selects what it finds (`ZmMailApp._handleLoadLaunch`). The
message opens in the reading pane, with the folders on the left; the list holds just that
message. `app=mail` is needed, otherwise the client picks the application by `view`. The message
number comes from the server and is encoded as a whole, so it cannot add parameters of its own to
the address: `soapreply_test` checks that. On 27.11.2026 you checked the sign-in with a token and
`view=msg` (the message opened on the whole page). After the switch to the address without a token
you wrote the same day that the rest works ("остальное всё ок"). I did not check opening a message
with `view=list` in the log separately.

### 5. Requests without escaping and with a wrong length (medium)

`zebra.cpp:854-859` and similar places: the login, the password and identifiers are put into XML
as they are. A password with `&` or `<` breaks the sign-in. `zebra.cpp:867`: `Content-Length` is
counted in characters, not bytes, so with a non-Latin password the tail of the request stays in
the connection and the server reads it as the start of the next request.

**Done.** Values are escaped, substitution is done in one pass, and the length is counted by
Qt's network stack.

### 6. Home-made HTTP parsing (medium)

`zebra.cpp:1511-1582`: the server's answer piles up in a buffer without a size limit, headers are
compared case-sensitively, chunked answers are glued together with mistakes.

**Done.** The exchange goes through `QNetworkAccessManager`. An answer over 32 MB is cut off, and
waiting is limited to 30 seconds. XML is parsed by `QXmlStreamReader` with a limit on entity
expansion (checked with the "billion laughs" test). A cut-off or damaged answer is no longer
taken for an empty mailbox.

### 7. Components out of support (medium)

`zebra.pro:30`: Qt 5 with the QtXmlPatterns module (removed in Qt 6) and OpenSSL 1.0.2/1.1.1.
Support for OpenSSL 1.1.1 ended in 2023, and the Qt mirror no longer has it.

**Done.** Ported to Qt 6.12.1. This is the last branch of Qt that supports Windows 10 (according
to the Qt documentation as of 27.11.2026); the next version of Qt will need Windows 11.

### 8. Password and token in the debug output (medium)

`zebra.h:4` (`#define DBG`), `zebra.cpp:874`, `:929`, `:979`, `:1031`: whole requests, with the
password and the token, are written to `qDebug`. In the release build the output is off
(`zebra.pro:38`); in a debug build any program of the same session sees it.

**Done.** Requests are not logged. Diagnostics are switched on with the environment variable
`ZEBRA_LOG=<file>` and hold the TLS parameters, the HTTP code, Zimbra error codes and counters.
They hold no passwords, tokens or message text.

### 9. A link without TLS (medium)

`zebra.cpp:490-493`: when the "About" window opens, the browser goes to `http://zebra.ermoler.ru`
by itself. Anyone on the way can spoof the page, and the domain belongs to a third party.

**Done.** The automatic visit is removed. The link inside the window leads to `https://` and opens
only on a click.

### 10-12. Small things (low)

- `zebra.cpp:717`: the autorun path without quotes. Fixed.
- `main.cpp:55-56`: the translation file could be loaded from the current directory. Now only
  from the resources or from the program's folder.
- Labels with TLS errors and with addresses from messages are switched to plain text.

### 14. Extra SOAP sessions (low)

Every sign-in opened a new session on the server. By default Zimbra keeps no more than five per
account (`zimbra_session_limit_soap = 5` in the 10.1.21 sources) and pushes out the oldest one,
for example the web client's session. Now only polling opens a session, and it reuses it.
I did not check the value of the limit on your server.

### 13. Stopping after a wrong password (medium)

In 1.0.1 polling stopped after three errors (`zebra.cpp:168`), but the counter lived in memory:
every restart gave three more attempts with a wrong password. With autorun this is a straight
road to a locked account, especially after a password change in the domain.

**Done** (`authguard.cpp`):

- Only the server's refusals of the sign-in (`account.AUTH_FAILED`) are counted. Network failures
  and other errors do not count, otherwise the program would fall silent after any outage of the
  server.
- The counter and the time of the last refusal are written to the registry at once
  (`AuthFailures`, `AuthFailedAt`), so three attempts are three attempts in total, not per start.
- There is a pause between attempts (80 % of the polling interval). A restart does not shorten it.
- After the third refusal the program stops contacting the server, the icon turns red, and a
  "Sign-in stopped" notice explains why. The same notice appears at every start and on a click on
  the icon, and a short text is shown in the icon's tooltip and in the settings window.
- The stop is lifted when the password is entered in the settings again, even the same one: the
  typing in the field is what counts. Changing the server or the account lifts it too. Just
  pressing OK is not enough. A successful sign-in resets the counter.

**Checked** (`authguard_test`): the stop at the third refusal, keeping the count and the pause
across a "restart", lifting the stop, resistance to garbage in the registry. The chain "wrong
password → three refusals of the server → notice" itself was not checked on a live server: that
takes three real failed sign-ins under your account, so that run is left to you.

### One copy per user (an improvement)

Not a finding but a new feature, with a security question. The lock is the named mutex
`Global\ZebraTray.<user SID>` (`singleinstance.cpp`): on a terminal server every user has their
own copy, and one user will not get a second copy even in another session. A second copy in the
same session wakes the first one through an event in the session namespace and closes; in another
session it says that Zebra is already running.

The risk of a global name: another user of the terminal server could create an object with that
name in advance and so keep Zebra from starting. So the mutex is created with access only for its
own user and SYSTEM, and a foreign object under that name is recognized (no access, or another
owner) and ignored: the lock is then taken in the namespace of its own session. Named pipes are
not used between the copies: connecting to a pipe created in advance by a foreign process would
let that process impersonate the user.

**Checked** on 27.11.2026: a second copy closes within a second with code 0, the first one gets
the signal, and one process remains. With the global name taken in advance (a mutex with access
only for SYSTEM), the first copy starts on the session lock, and the second one sees that and
closes. The case "the object was created by another user" and work in two sessions of one user on
a terminal server were not checked: that needs a second account.

### Notifications (an improvement)

The system notifications are replaced with the program's own window (`notificationpopup.cpp`): on
machines where Windows notifications are off (`ToastEnabled = 0`, as on the test machine), Windows
showed old "balloons". The new-mail notice holds senders and subjects, that is, text from
messages, so every label of the window works as plain text only, and tooltips with text from
messages and from the server are escaped (`Theme::plainToolTip`). Checked in `screens`: a message
with HTML in the subject is shown literally in the notice. In the new-mail notice every line
(sender, subject) is cut with an ellipsis, and line breaks and tabs from messages are collapsed
into spaces.

A difference from the system notifications: Zebra's window does not obey the "Do not disturb"
mode of Windows and does not go to the notification center.

### Installers and defaults (an improvement, 1.0.1)

Since version 1.0.1 there are two installers: the MSI package (`installer/zebra.wxs`) and
`setup.exe` (`installer/setup`). `setup.exe` is a small C++ program that carries the same MSI
package inside. It parses the switches (`/server`, `/domain`, `/quiet` and the rest) and hands
them to `msiexec` as the properties `SERVER` and `DOMAIN`. What was done for security:

- **Install location.** Both put the program into `Program Files`: the user cannot write there,
  so nobody can plant a DLL next to `zebra.exe`.
- **DLL loading.** `setup.exe` is usually started from the Downloads folder, where foreign DLLs
  may lie. The first thing it does is `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)`:
  everything Windows loads later (for a message box, for example) comes from System32 only. It is
  linked statically and imports only system libraries (kernel32, user32, shell32, advapi32,
  msvcrt); the build script `tools/build-setup.ps1` checks that.
- **Temporary files.** The package is written into a new folder with a unique name in the user's
  temporary folder, which only that user can write to. msiexec is started from System32 by its
  full path. The folder is removed after the installation.
- **Rights.** `setup.exe` itself asks for no administrator rights: msiexec asks for them at the
  moment of installing, as when the .msi is opened by hand. So "Launch Zebra" at the end of the
  installation starts the program as the user, not elevated.
- **Switches.** The values of `/server` and `/domain` are checked before they go to msiexec: only
  letters, digits, "-" and dots, plus a port 1–65535 for the server. Quotes, spaces and the signs
  `=` and `/` cannot get into msiexec's command line. A wrong switch or value gives code 1639,
  and nothing is started.
- **Registry.** The values go to `HKLM\SOFTWARE\Skylevels\Zebra` (`DefaultServer`,
  `DefaultDomain`); only an administrator can write there. Zebra checks them the same way: the
  server is only a host name with a port, without a scheme, a path or credentials. A leading
  `https://` is dropped; `http://` and invalid values are ignored, and that goes to the log. The
  values only fill the empty fields of the settings. The connection is still HTTPS only, with
  certificate verification.
- **The "@domain" login.** A login without a user name is neither saved nor sent to the server.
  So an unfinished field uses up no sign-in attempts and does not bring the stop after three
  refusals any closer.
- **Risk.** Only an administrator of the computer can set the default server. The same person
  could replace the program itself, so this adds no new threat. The server is visible in the
  settings before the user saves the password.

**Checked** on 27.11.2026:
- `setup_test`: parsing of the switches and the msiexec command line, including refusal of attempts
  to add parameters of one's own to it;
- `appsettings_test`: checks of the values from the registry;
- `screens`: the "@domain" login field: the cursor is in front of the domain when the window opens
  and after Tab;
- the tables of the built MSI were read: writes to HKLM only, the component conditions, keeping
  the values across upgrades, both languages;
- the package inside `setup.exe` matches the MSI byte for byte;
- wrong switches give code 1639 and leave no temporary files;
- Windows Defender (signatures of 27.11.2026) found no threats in either file.

**A bug of `setup.exe` 1.0.1 (fixed in 1.0.2, 30.11.2026).** On a Russian Windows the
installer did not start: msiexec exited with code 1624 before showing its window. The cause:
Windows Installer applies the embedded Russian transform "1049" by itself, and `setup.exe`
named it once more in `TRANSFORMS`. The second opening of the same transform fails
(error 2203). Now `setup.exe` passes no language. When an installation fails, it shows the
code and the error text, even if msiexec did not get to open a window of its own.

**Checked** on 30.11.2026 on the user's computer, under an account without administrator
rights:
- a double click on `setup.exe` opens the "Установка Зебра" window in Russian; after
  "Cancel" msiexec returns 1602, and the temporary folder is removed;
- in quiet mode with `/server` and `/domain` the values reach msiexec (`SERVER`, `DOMAIN`),
  Russian is chosen once, and the installation stops at error 1925: the account has no
  administrator rights;
- Windows Installer opens the MSI without `TRANSFORMS` in Russian by itself;
- installing 1.0.2 with `setup.exe` and no switches. After "Install", Windows Installer asked
  for administrator credentials (UAC), and the user entered them. The program went to
  `C:\Program Files\ZebraTray` (19 files), and a "Зебра" Start menu shortcut and a "Зебра 1.0.2"
  entry in "Programs and Features" appeared. Zebra started from the last page as the user, not
  as the administrator, and set its autorun to the installed copy. No server or domain was
  given, and the key `HKLM\SOFTWARE\Skylevels\Zebra` was not created. The user confirmed that
  it started and everything is fine.

**Not checked:** an upgrade from an earlier version (Zebra had not been installed on this
computer before), removal, an installation with `/server` and `/domain` (the values written to
the registry), and a quiet installation run as administrator. Neither `setup.exe` nor the MSI
is signed.

## What is left and what is worth doing

- **A check under the account.** On 27.11.2026 the program's log on the production server
  confirmed a sign-in at the first attempt and polling once a minute: the server reported version
  `10.1.21_GA_4899 FOSS`, there were no errors, and the session is reused. Opening the mail in the
  browser with sign-in to the account and "Mark as read" work: you checked that by hand, without a
  log. Meeting reminders and the stop after a wrong password are not checked yet.
- **Installation.** Install into a folder the user cannot write to (`Program Files`), otherwise any
  of the user's programs can replace a DLL next to `zebra.exe`. Both installers do so. If you copy
  the `dist\ZebraTray` folder by hand instead, this rule is up to you.
- **Signing.** `zebra.exe`, `setup.exe` and the MSI are not signed. For distribution to computers
  it is worth signing them with the organization's certificate.
- **Windows 10.** Qt 6.12 is the last branch that supports it.
- **Settings.** The server, the login and the filter are still kept in the registry in Base64.
  They are not secrets.
- `win.cpp`: when looking for the browser window, the program sends `WM_GETTEXT` to other
  programs' windows; a hung window will hang it too. Not security, but reliability.
- The repository has `zebra.pro.user` with the original author's paths. It does no harm, but the
  file is not needed.

Bugs noticed outside security; the behavior was not changed:
- reminders of **tasks** are requested but not shown (the parser looks only at `appt`);
- "Mark as read" marks one message, the first unread message of a conversation.

## How to repeat

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-qt6.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\test.ps1 -Server mail.example.com
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1 -Deploy
powershell -NoProfile -ExecutionPolicy Bypass -File tools\setup-wix.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build-setup.ps1 -SkipBuild
```
