#ifndef _BANDESK_UPDATE_INSTALL_H_
#define _BANDESK_UPDATE_INSTALL_H_

#include <windows.h>

#include <string>

namespace crossdesk {

// "install-update:<UTF-8 job directory>"
inline constexpr char kInstallUpdateCommandPrefix[] = "install-update:";

// Starts the installed updater for a prepared update, with the elevated token
// of the administrator signed in to session_id. This replaces only the UAC
// click: the updater still verifies the release signature and accepts nothing
// but a newer version. Fails for standard users, who keep the UAC prompt.
bool StartUpdateInstall(DWORD session_id, const std::string& job, DWORD* pid,
                        std::string* error, DWORD* error_code);

}  // namespace crossdesk
#endif
