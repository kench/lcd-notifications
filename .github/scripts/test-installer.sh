#!/bin/sh
# Installs, upgrades over a running copy, and uninstalls the Windows installer,
# silently, checking each step. For CI (Git Bash on a Windows runner): it
# installs into the runner user's %LOCALAPPDATA%.
#
#   .github/scripts/test-installer.sh <setup.exe> <version>
set -eu

setup=$1
version=$2
dir="$(cygpath -u "$LOCALAPPDATA")/Programs/LCD Notifications"
exe="$dir/lcd-notifications.exe"
key='HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\LcdNotifications'

fail() {
  echo "::error::$1"
  exit 1
}

running() {
  tasklist //FI "IMAGENAME eq lcd-notifications.exe" //NH | grep -qi lcd-notifications
}

echo "Install"
"$setup" //S
test -f "$exe" || fail "not installed: $exe"
out=$("$exe" --version | tr -d '\r')
test "$out" = "lcd-notifications $version" || fail "installed --version: $out"
reg query "$key" //v DisplayVersion | grep -q "$version" || fail "no uninstall entry"
test -f "$(cygpath -u "$APPDATA")/Microsoft/Windows/Start Menu/Programs/LCD Notifications.lnk" ||
  fail "no Start menu shortcut"

echo "Upgrade over a running copy"
"$exe" &
sleep 3
running || fail "the installed app didn't start"
"$setup" //S
sleep 1
running && fail "the installer didn't close the running app"
test -f "$exe" || fail "missing after the upgrade"

echo "Uninstall"
# As Settings > Apps runs it (QuietUninstallString). The uninstaller copies
# itself to %TEMP% and returns at once, so wait for it. (Running it in place
# with _?= would wait, but NSIS needs that argument unquoted, and Git Bash
# quotes it because the folder's name has a space.)
"$dir/uninstall.exe" //S
for _ in $(seq 60); do
  if ! test -e "$exe" && ! reg query "$key" >/dev/null 2>&1; then
    break
  fi
  sleep 0.5
done
test -e "$exe" && fail "still installed"
reg query "$key" >/dev/null 2>&1 && fail "uninstall entry left behind"
test -e "$(cygpath -u "$APPDATA")/Microsoft/Windows/Start Menu/Programs/LCD Notifications.lnk" &&
  fail "Start menu shortcut left behind"
echo "OK"
