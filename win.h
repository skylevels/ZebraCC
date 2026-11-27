#ifndef WIN_H
#define WIN_H

#include <windows.h>


#include <qbytearray.h>
#include <qlist.h>
#include <qstring.h>
#include <qstringlist.h>



LPTSTR GetLastErrorText(LPTSTR lpszBuf, DWORD dwSize, DWORD res);

LPTSTR GetLastErrorQText(QString * QBuf, DWORD res);

long showBrowser();

// Windows DPAPI: the result can be decrypted only by the same Windows user on the
// same machine. An empty array means failure.
QByteArray protectForCurrentUser(const QByteArray &plain);
QByteArray unprotectForCurrentUser(const QByteArray &blob, bool *ok = nullptr);

// Plays a PCM .wav held in memory without blocking; the data must stay alive.
void playWaveAsync(const QByteArray &wav);


#endif // WIN_H
