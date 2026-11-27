#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QString>

class QSettings;

// Decisions about the stored settings that do not depend on the windows, kept apart so
// they can be tested against an INI file instead of the user's registry.
namespace AppSettings
{
// True only on the very first start of the program for this user: nothing has been
// configured yet. Upgrades from older versions, which already have a server or a
// login stored, are not a first start, so their choices (autorun off, no sound) stay.
// Marks the store, so it is true once.
bool takeFirstRun(QSettings &store);

// The original Zebra (deepbadger/Zebra, up to 1.0.1) had one sender filter ("RX"): a white or a black list
// depending on "stateRX". Moves its text to "RXWhite" or "RXBlack" and removes the old
// keys. Returns true when there was something to move.
bool migrateSenderFilter(QSettings &store);

// The regular expression of a sender filter field. The field may hold several
// expressions, one per line: they are alternatives, as if joined with "|". A single
// line is used as it is. A "|" at the start or the end of a line is dropped: that empty
// alternative would match every sender.
QString senderFilterPattern(const QString &fieldText);

// Defaults for every user of the PC, set by its administrator: the installers write
// them (setup.exe /server and /domain, the MSI properties SERVER and DOMAIN), a group
// policy can too. They live in HKEY_LOCAL_MACHINE\SOFTWARE\Skylevels\Zebra (kMachineKey),
// string values DefaultServer and DefaultDomain, and only fill the empty fields of the
// settings window: what the user saves is what counts from then on.
extern const char kMachineKey[];
struct InstallDefaults
{
  QString server;   // a host name with an optional port, or empty
  QString domain;   // a mail domain without "@", or empty
};
// A value that is not a server name or a domain is left out.
InstallDefaults readInstallDefaults(QSettings &machine);

// A server name as the settings field takes it: a host name with an optional port.
// "https://" in front and "/" at the end are dropped. Empty for anything else: another
// scheme, a path, a user name, spaces.
QString cleanServerName(const QString &text);

// A mail domain, without the "@" in front. Empty when the text is not a domain name.
QString cleanMailDomain(const QString &text);

// The login field of a user who has not set a login yet: "@domain", so that only the
// user name is left to type in front of it. Empty without a domain.
QString loginTemplate(const QString &domain);

// True when the login has a user name: it is neither empty nor just "@domain".
bool loginHasUserName(const QString &login);
}

#endif // APPSETTINGS_H
