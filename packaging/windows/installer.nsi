; The Windows installer, built with NSIS 3 (makensis). It installs for the
; current user only (no administrator rights), into
; %LOCALAPPDATA%\Programs\LCD Notifications, with a Start menu shortcut and an
; entry in Settings > Apps for uninstalling. Installing over an older version
; upgrades it. Settings (registry, Credential Manager) are left alone, and kept
; on uninstall.
;
;   makensis /DVERSION=0.2.0 /DSTAGE=<folder> [/DARCH=arm64] [/DOUTFILE=<setup.exe>]
;            [/DSIGN_SCRIPT=<sign.cmd>] installer.nsi
;
; STAGE holds lcd-notifications.exe, README.md, LICENSE and
; THIRD-PARTY-NOTICES.txt, as the release zip does. ARCH is the app's: x64
; (the default; it also runs on Windows on Arm, emulated) or arm64 (Windows
; on Arm only). Both install to the same place, so one replaces the other.
;
; SIGN_SCRIPT, if given, is a batch file that signs the file it's passed
; (tools/sign-release.sh writes it): makensis runs it on the uninstaller and
; then the installer, and fails if it does. Its path must have no spaces and no
; quotes: makensis runs the command through cmd, which drops a leading quote.

Unicode true
ManifestDPIAware true
SetCompressor /SOLID lzma
RequestExecutionLevel user

!ifndef VERSION
  !error "Pass /DVERSION=<x.y.z>"
!endif
!ifndef STAGE
  !error "Pass /DSTAGE=<folder with the files to install>"
!endif
!ifndef ARCH
  !define ARCH "x64"
!endif
!if "${ARCH}" != "x64"
  !if "${ARCH}" != "arm64"
    !error "ARCH must be x64 or arm64, not ${ARCH}"
  !endif
!endif
!ifndef OUTFILE
  !define OUTFILE "lcd-notifications-${VERSION}-windows-${ARCH}-setup.exe"
!endif

!define APP_NAME "LCD Notifications"
!define APP_EXE "lcd-notifications.exe"
; The app's hidden window (src/windows/main.cc): closing it quits the app.
!define WINDOW_CLASS "LcdNotificationsTray"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LcdNotifications"
; Start at sign-in: the same value src/windows/autostart.h writes.
!define RUN_KEY "Software\Microsoft\Windows\CurrentVersion\Run"
!define RUN_VALUE "LCD Notifications"

!include "MUI2.nsh"
!include "WinMessages.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!include "WinVer.nsh"
!include "x64.nsh"

Name "${APP_NAME}"
OutFile "${OUTFILE}"
!ifdef SIGN_SCRIPT
  !uninstfinalize '${SIGN_SCRIPT} "%1"' = 0
  !finalize '${SIGN_SCRIPT} "%1"' = 0
!endif
InstallDir "$LOCALAPPDATA\Programs\${APP_NAME}"
InstallDirRegKey HKCU "${UNINSTALL_KEY}" "InstallLocation"
BrandingText "${APP_NAME} ${VERSION}"

VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "${APP_NAME} ${VERSION} setup (${ARCH})"
VIAddVersionKey "LegalCopyright" "Apache License 2.0"

!define MUI_ICON "..\..\resources\icon\app.ico"
!define MUI_UNICON "..\..\resources\icon\app.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Start ${APP_NAME} now"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; Asks a running copy of the app to quit (it leaves "Not running" on the
; display), and waits up to 10 s for it to go, so its .exe can be replaced or
; removed.
!macro DEFINE_CLOSE_APP PREFIX
  Function ${PREFIX}CloseApp
    FindWindow $0 "${WINDOW_CLASS}" ""
    ${If} $0 = 0
      Return
    ${EndIf}
    DetailPrint "Closing ${APP_NAME}..."
    SendMessage $0 ${WM_CLOSE} 0 0 /TIMEOUT=10000
    StrCpy $1 0
    ${Do}
      FindWindow $0 "${WINDOW_CLASS}" ""
      ${If} $0 = 0
        ; The window is gone; give the process a moment to exit.
        Sleep 500
        Return
      ${EndIf}
      Sleep 200
      IntOp $1 $1 + 1
    ${LoopUntil} $1 >= 50
    MessageBox MB_OKCANCEL|MB_ICONEXCLAMATION \
      "${APP_NAME} is still running. Quit it from its tray icon, then click OK." \
      /SD IDCANCEL IDOK check_again
    Abort
    check_again:
    FindWindow $0 "${WINDOW_CLASS}" ""
    ${If} $0 <> 0
      Abort
    ${EndIf}
    Sleep 500
  FunctionEnd
!macroend
!insertmacro DEFINE_CLOSE_APP ""
!insertmacro DEFINE_CLOSE_APP "un."

Function .onInit
!if "${ARCH}" == "arm64"
  ${IfNot} ${IsNativeARM64}
    MessageBox MB_OK|MB_ICONSTOP "This is ${APP_NAME} for Windows on Arm. On other PCs, use the x64 setup." /SD IDOK
    Abort
  ${EndIf}
!else
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "${APP_NAME} needs 64-bit Windows." /SD IDOK
    Abort
  ${EndIf}
!endif
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_OK|MB_ICONSTOP "${APP_NAME} needs Windows 10 or later." /SD IDOK
    Abort
  ${EndIf}
FunctionEnd

Section "Install"
  Call CloseApp
  SetOutPath "$INSTDIR"
  File "${STAGE}\${APP_EXE}"
  File "${STAGE}\README.md"
  File "${STAGE}\LICENSE"
  File "${STAGE}\THIRD-PARTY-NOTICES.txt"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  CreateShortcut "$SMPROGRAMS\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}"

  ; If the app starts at sign-in, point that at this copy (the folder may
  ; have changed). Whether it does is left to its tray menu.
  ReadRegStr $0 HKCU "${RUN_KEY}" "${RUN_VALUE}"
  ${If} $0 != ""
    WriteRegStr HKCU "${RUN_KEY}" "${RUN_VALUE}" '"$INSTDIR\${APP_EXE}"'
  ${EndIf}

  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" '"$INSTDIR\${APP_EXE}"'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegStr HKCU "${UNINSTALL_KEY}" "URLInfoAbout" "https://github.com/kench/lcd-notifications"
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  WriteRegDWORD HKCU "${UNINSTALL_KEY}" "EstimatedSize" $0
SectionEnd

Section "Uninstall"
  Call un.CloseApp
  DeleteRegValue HKCU "${RUN_KEY}" "${RUN_VALUE}"
  Delete "$SMPROGRAMS\${APP_NAME}.lnk"
  Delete "$INSTDIR\${APP_EXE}"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\THIRD-PARTY-NOTICES.txt"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${UNINSTALL_KEY}"
SectionEnd
