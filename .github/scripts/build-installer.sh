#!/bin/sh
# Builds the Windows installer (packaging/windows/installer.nsi) with NSIS's
# makensis. Run from the repository's root in Git Bash on Windows; NSIS_HOME
# overrides where NSIS is installed.
#
#   .github/scripts/build-installer.sh <version> <folder with the files> <setup.exe> [x64|arm64]
#
# The architecture is the app's in the folder (x64 by default).
set -eu

version=$1
stage=$2
out=$3
arch=${4:-x64}
makensis="${NSIS_HOME:-C:/Program Files (x86)/NSIS}/makensis.exe"

# -D, not /D: Git Bash would take /DVERSION=... for a path and rewrite it.
# makensis runs from the script's folder, so the paths are absolute.
"$makensis" -V2 -WX \
  -DVERSION="$version" \
  -DARCH="$arch" \
  -DSTAGE="$(cygpath -wa "$stage")" \
  -DOUTFILE="$(cygpath -wa "$out")" \
  packaging/windows/installer.nsi
