#ifndef APPSETTINGS_H
#define APPSETTINGS_H

class QSettings;
class QString;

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
}

#endif // APPSETTINGS_H
