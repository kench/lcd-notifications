#ifndef LCDN_SRC_WINDOWS_OBS_SETTINGS_H_
#define LCDN_SRC_WINDOWS_OBS_SETTINGS_H_

#include <windows.h>

#include "obs/client.h"

namespace lcdn::windows {

// The OBS settings: whether to connect, the host and the port in
// HKCU\Software\LcdNotifications\OBS, and the password in Windows Credential
// Manager (a generic credential, "LcdNotifications:OBS"), never in a file or
// the registry. Defaults if nothing is saved: connect to localhost:4455 with
// no password.
obs::Settings LoadObsSettings();

// Shows the OBS connection dialog. True if the user saved changes.
bool EditObsSettings(HINSTANCE instance, HWND owner);

}  // namespace lcdn::windows

#endif  // LCDN_SRC_WINDOWS_OBS_SETTINGS_H_
