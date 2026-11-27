#ifndef SINGLEINSTANCE_H
#define SINGLEINSTANCE_H

#include <windows.h>

#include <QByteArray>
#include <QString>

// One running copy per Windows user.
//
// The lock is a named mutex in the Global namespace whose name contains the user's
// SID, so on a terminal server every user gets a copy of their own, and the same user
// cannot start a second one, not even from another session. The mutex is created with
// a DACL that lets in only this user; a mutex under that name created by somebody else
// (an attempt to keep the user's notifier from starting) is recognised by its owner and
// ignored.
//
// A second copy started in the same session wakes the first one through a named event
// in that session's namespace, then quits.
class SingleInstance
{
public:
  enum Status {
    Primary,                // this copy runs
    RunningInThisSession,   // another copy runs in this session: activateRunning(), quit
    RunningInOtherSession   // another copy of this user runs in another session: quit
  };

  SingleInstance();
  ~SingleInstance();
  SingleInstance(const SingleInstance &) = delete;
  SingleInstance &operator=(const SingleInstance &) = delete;

  Status status() const { return m_status; }

  // Primary only: an auto-reset event that is signalled when another copy is started
  // in this session. Null if it could not be created.
  HANDLE activationEvent() const { return m_event; }

  // RunningInThisSession only: wakes up the running copy.
  bool activateRunning() const;

private:
  bool takeLock(const wchar_t *ns);

  Status m_status = Primary;
  QString m_sid;                  // S-1-5-21-...
  QString m_name;                 // ZebraTray.<SID>
  HANDLE m_mutex = nullptr;
  HANDLE m_event = nullptr;
  PSID m_user = nullptr;          // points into m_tokenUser
  QByteArray m_tokenUser;
};

#endif // SINGLEINSTANCE_H
