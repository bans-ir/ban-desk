#include "update_install.h"

#include <Userenv.h>
#include <WtsApi32.h>
#include <objbase.h>
#include <sddl.h>
#include <shlobj.h>

#include <filesystem>

namespace crossdesk {
namespace {
namespace fs = std::filesystem;

struct Handle {
  HANDLE value = nullptr;
  ~Handle() { if (value) CloseHandle(value); }
};

struct Descriptor {
  PSECURITY_DESCRIPTOR value = nullptr;
  SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), nullptr, FALSE};
  explicit Descriptor(const wchar_t* sddl) {
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, &value, nullptr))
      attributes.lpSecurityDescriptor = value;
  }
  ~Descriptor() { if (value) LocalFree(value); }
};

fs::path InstalledUpdater() {
  wchar_t buffer[32768];
  const DWORD size = GetModuleFileNameW(nullptr, buffer, 32768);
  if (!size || size >= 32768) return {};
  return fs::path(std::wstring(buffer, size)).parent_path() / L"bandesk_updater.exe";
}

// Only a plain directory path on a local disk; it ends up on a command line.
bool ValidJob(const fs::path& job) {
  const auto text = job.wstring();
  if (text.size() < 4 || text.size() > 1024 || text[1] != L':' || text[2] != L'\\' ||
      text.back() == L'\\' || text.find_first_of(L"\"<>|?*\r\n") != std::wstring::npos) return false;
  for (const auto& part : job) if (part == L"..") return false;
  return GetDriveTypeW(text.substr(0, 3).c_str()) == DRIVE_FIXED;
}

// The installer replaces the updater, so it has to run from somewhere else.
// Only administrators and SYSTEM can write to this directory.
fs::path PrivateCopy(const fs::path& updater) {
  PWSTR base = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, nullptr, &base))) return {};
  const fs::path root(base);
  CoTaskMemFree(base);
  GUID id{};
  wchar_t name[64] = {};
  if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, name, 64)) return {};
  const auto directory = root / (std::wstring(L"BanDesk-updater-") + name);
  Descriptor security(L"O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)");
  if (!security.value || !CreateDirectoryW(directory.c_str(), &security.attributes)) return {};
  const auto copy = directory / updater.filename();
  const bool copied = CopyFileW(updater.c_str(), copy.c_str(), TRUE) != FALSE;
  const DWORD error = GetLastError();
  if (copied) {
    MoveFileExW(copy.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    MoveFileExW(directory.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    return copy;
  }
  RemoveDirectoryW(directory.c_str());
  SetLastError(error);
  return {};
}
}  // namespace

bool StartUpdateInstall(DWORD session_id, const std::string& job_text, DWORD* pid,
                        std::string* error, DWORD* error_code) {
  const auto fail = [&](const char* reason) {
    *error_code = GetLastError();
    *error = reason;
    return false;
  };
  SetLastError(ERROR_INVALID_PARAMETER);
  fs::path job;
  try { job = fs::u8path(job_text); } catch (const std::exception&) {}
  if (!ValidJob(job)) return fail("invalid_update_job");

  Handle user;
  if (!WTSQueryUserToken(session_id, &user.value)) return fail("user_token_unavailable");
  TOKEN_ELEVATION_TYPE elevation{};
  DWORD bytes = 0;
  if (!GetTokenInformation(user.value, TokenElevationType, &elevation, sizeof(elevation), &bytes))
    return fail("elevation_query_failed");
  if (elevation != TokenElevationTypeLimited) {
    SetLastError(ERROR_ELEVATION_REQUIRED);
    return fail("no_elevated_token");
  }
  TOKEN_LINKED_TOKEN linked{};
  if (!GetTokenInformation(user.value, TokenLinkedToken, &linked, sizeof(linked), &bytes))
    return fail("linked_token_unavailable");
  Handle elevated{linked.LinkedToken}, primary;
  if (!DuplicateTokenEx(elevated.value, TOKEN_ALL_ACCESS, nullptr, SecurityImpersonation,
                        TokenPrimary, &primary.value)) return fail("duplicate_token_failed");

  const auto updater = PrivateCopy(InstalledUpdater());
  if (updater.empty()) return fail("updater_copy_failed");
  std::wstring command = L"\"" + updater.wstring() + L"\" --install \"" + job.wstring() + L"\"";
  // The unelevated coordinator waits for this process and reads its exit code.
  Descriptor security(L"D:(A;;GA;;;SY)(A;;GA;;;BA)(A;;0x101000;;;AU)");
  void* environment = nullptr;
  CreateEnvironmentBlock(&environment, primary.value, FALSE);
  STARTUPINFOW startup{sizeof(startup)};
  startup.lpDesktop = const_cast<LPWSTR>(L"winsta0\\default");
  PROCESS_INFORMATION process{};
  const auto cwd = updater.parent_path();
  const BOOL created = CreateProcessAsUserW(
      primary.value, updater.c_str(), command.data(), security.value ? &security.attributes : nullptr,
      nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW, environment, cwd.c_str(),
      &startup, &process);
  const DWORD create_error = GetLastError();
  if (environment) DestroyEnvironmentBlock(environment);
  SetLastError(create_error);
  if (!created) return fail("updater_start_failed");
  *pid = process.dwProcessId;
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return true;
}
}  // namespace crossdesk
