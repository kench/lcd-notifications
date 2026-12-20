#!/bin/sh
# Prints THIRD-PARTY-NOTICES.txt for a release: the licence text of every vcpkg
# port linked into the app (each port installs it as share/<port>/copyright),
# leaving out vcpkg's own build helpers (vcpkg-*), which aren't linked.
#
#   .github/scripts/third-party-notices.sh build/vcpkg_installed/x64-windows-static
set -eu

dir=$1
found=0
echo "lcd-notifications includes the following third-party software."
for copyright in "$dir"/share/*/copyright; do
  port=$(basename "$(dirname "$copyright")")
  case "$port" in vcpkg-*) continue ;; esac
  found=1
  printf '\n================================================================\n'
  printf '%s\n' "$port"
  printf '================================================================\n\n'
  cat "$copyright"
done
if [ "$found" -eq 0 ]; then
  echo "no copyright files under $dir/share" >&2
  exit 1
fi
