#include "singleinstance.h"

#include <aclapi.h>
#include <sddl.h>

#include <QDebug>
#include <QThread>

namespace
{
std::wstring wide(const QString &s)
{
  return s.toStdWString();
}

// Created objects: full access for this user and for SYSTEM, nobody else.
class UserOnlyAttributes
{
public:
  explicit UserOnlyAttributes(const QString &sid)
  {
    const QString sddl = QStringLiteral("D:P(A;;GA;;;%1)(A;;GA;;;SY)").arg(sid);
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
          reinterpret_cast<LPCWSTR>(sddl.utf16()), SDDL_REVISION_1, &m_sd, nullptr)) {
      m_sa.nLength = sizeof(m_sa);
      m_sa.lpSecurityDescriptor = m_sd;
      m_sa.bInheritHandle = FALSE;
    }
  }
  ~UserOnlyAttributes()
  {
    if (m_sd)
      LocalFree(m_sd);
  }
  SECURITY_ATTRIBUTES *get() { return m_sd ? &m_sa : nullptr; }

private:
  PSECURITY_DESCRIPTOR m_sd = nullptr;
  SECURITY_ATTRIBUTES m_sa = {};
};

// Was the object created by this user (or, for an elevated copy, by Administrators)?
bool ownedBy(HANDLE object, PSID user)
{
  PSID owner = nullptr;
  PSECURITY_DESCRIPTOR sd = nullptr;
  if (GetSecurityInfo(object, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION,
                      &owner, nullptr, nullptr, nullptr, &sd) != ERROR_SUCCESS)
    return false;
  const bool ours = owner && (EqualSid(owner, user) || IsWellKnownSid(owner, WinBuiltinAdministratorsSid));
  LocalFree(sd);
  return ours;
}
}

SingleInstance::SingleInstance()
{
  HANDLE token = nullptr;
  if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    if (size > 0) {
      m_tokenUser.resize(int(size));
      if (GetTokenInformation(token, TokenUser, m_tokenUser.data(), size, &size))
        m_user = reinterpret_cast<TOKEN_USER *>(m_tokenUser.data())->User.Sid;
    }
    CloseHandle(token);
  }
  LPWSTR sidText = nullptr;
  if (!m_user || !ConvertSidToStringSidW(m_user, &sidText)) {
    qWarning() << "zebra: cannot read the user SID, running without the single-copy lock";
    return;
  }
  m_sid = QString::fromWCharArray(sidText);
  m_name = QStringLiteral("ZebraTray.") + m_sid;
  LocalFree(sidText);

  // One per user on the whole machine; if that name is taken by someone else's object,
  // fall back to one per user and session.
  if (!takeLock(L"Global\\"))
    takeLock(L"Local\\");

  if (m_status != Primary)
    return;

  UserOnlyAttributes sa(m_sid);
  const std::wstring eventName = L"Local\\" + wide(m_name) + L".Activate";
  m_event = CreateEventW(sa.get(), FALSE, FALSE, eventName.c_str());
  if (m_event && GetLastError() == ERROR_ALREADY_EXISTS && !ownedBy(m_event, m_user)) {
    qWarning() << "zebra: the activation event name is taken by another account";
    CloseHandle(m_event);
    m_event = nullptr;
  }
}

SingleInstance::~SingleInstance()
{
  if (m_event)
    CloseHandle(m_event);
  if (m_mutex)
    CloseHandle(m_mutex);
}

// Returns true when the lock is taken or another legitimate copy holds it (m_status
// tells which); false when the name is unusable (taken by someone else, or an error).
bool SingleInstance::takeLock(const wchar_t *ns)
{
  UserOnlyAttributes sa(m_sid);
  const std::wstring name = ns + wide(m_name);
  HANDLE mutex = CreateMutexW(sa.get(), FALSE, name.c_str());
  const DWORD error = GetLastError();

  if (!mutex) {
    // Our own copies create the mutex with access for this user, so a refusal means
    // the name was taken by another account.
    qWarning() << "zebra: single-copy lock" << QString::fromWCharArray(name.c_str())
               << "is not usable, error" << error;
    return false;
  }
  if (error != ERROR_ALREADY_EXISTS) {
    m_mutex = mutex;   // first copy
    return true;
  }
  if (!ownedBy(mutex, m_user)) {
    qWarning() << "zebra: single-copy lock" << QString::fromWCharArray(name.c_str())
               << "was created by another account, ignoring it";
    CloseHandle(mutex);
    return false;
  }
  CloseHandle(mutex);

  // Another copy of this user runs. Is it in this session? Its activation event lives
  // in the session namespace. Allow it a moment: it creates the event right after the lock.
  const std::wstring eventName = L"Local\\" + wide(m_name) + L".Activate";
  for (int attempt = 0; attempt < 10; ++attempt) {
    HANDLE event = OpenEventW(SYNCHRONIZE, FALSE, eventName.c_str());
    if (event) {
      CloseHandle(event);
      m_status = RunningInThisSession;
      return true;
    }
    QThread::msleep(100);
  }
  m_status = RunningInOtherSession;
  return true;
}

bool SingleInstance::activateRunning() const
{
  if (m_name.isEmpty())
    return false;
  const std::wstring eventName = L"Local\\" + wide(m_name) + L".Activate";
  HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, eventName.c_str());
  if (!event)
    return false;
  // Let the running copy bring its window to the front if it shows one.
  AllowSetForegroundWindow(ASFW_ANY);
  const bool ok = SetEvent(event);
  CloseHandle(event);
  return ok;
}
