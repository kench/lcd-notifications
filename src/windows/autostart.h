#ifndef LCDN_SRC_WINDOWS_AUTOSTART_H_
#define LCDN_SRC_WINDOWS_AUTOSTART_H_

namespace lcdn::windows {

// Starting the app when the user signs in: a value named kRunValueName in
// HKCU\Software\Microsoft\Windows\CurrentVersion\Run, holding this .exe's
// quoted path. The installer (packaging/windows/installer.nsi) uses the same
// name: it repoints the value on upgrade and removes it on uninstall.
inline constexpr wchar_t kRunValueName[] = L"LCD Notifications";

bool StartsAtSignIn();
// True if the change was saved.
bool SetStartAtSignIn(bool enabled);

}  // namespace lcdn::windows

#endif  // LCDN_SRC_WINDOWS_AUTOSTART_H_
