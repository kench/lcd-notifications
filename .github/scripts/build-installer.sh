#!/bin/sh
# Builds the Windows installer (packaging/windows/installer.nsi) with NSIS's
# makensis. Run from the repository's root in Git Bash on Windows; NSIS_HOME
# overrides where NSIS is installed.
#
#   .github/scripts/build-installer.sh <version> <folder with the files> <setup.exe> [x64|arm64]
#
# The architecture is the app's in the folder (x64 by default). With SIGN_SCRIPT
# set to a batch file that signs the file it's passed, the uninstaller and the
# installer are signed as they're built (tools/sign-release.sh does this).
set -eu

version=$1
stage=$2
out=$3
arch=${4:-x64}
makensis="${NSIS_HOME:-C:/Program Files (x86)/NSIS}/makensis.exe"
sign=
if [ -n "${SIGN_SCRIPT:-}" ]; then
  # The short (8.3) path: makensis runs it through cmd, which a space breaks.
  sign="-DSIGN_SCRIPT=$(cygpath -wsa "$SIGN_SCRIPT")"
fi

# -D, not /D: Git Bash would take /DVERSION=... for a path and rewrite it.
# makensis runs from the script's folder, so the paths are absolute.
"$makensis" -V2 -WX \
  -DVERSION="$version" \
  -DARCH="$arch" \
  ${sign:+"$sign"} \
  -DSTAGE="$(cygpath -wa "$stage")" \
  -DOUTFILE="$(cygpath -wa "$out")" \
  packaging/windows/installer.nsi
