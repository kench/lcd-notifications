#!/bin/sh
# Prints THIRD-PARTY-NOTICES.txt for a release: the licence text of every vcpkg
# port linked into the app (each port installs it as share/<port>/copyright),
# leaving out vcpkg's own build helpers (vcpkg-*), which aren't linked, the
# attribution and licence of the app icon (OpenMoji, CC BY-SA 4.0), and the
# fonts drawn into resources/fonts/noto-cjk.bin (Noto, OFL 1.1). Run from the
# repository's root.
#
#   .github/scripts/third-party-notices.sh build/vcpkg_installed/x64-windows-static
set -eu

section() {
  printf '\n================================================================\n'
  printf '%s\n' "$1"
  printf '================================================================\n\n'
}

dir=$1
found=0
echo "lcd-notifications includes the following third-party software."
for copyright in "$dir"/share/*/copyright; do
  port=$(basename "$(dirname "$copyright")")
  case "$port" in vcpkg-*) continue ;; esac
  found=1
  section "$port"
  cat "$copyright"
done
if [ "$found" -eq 0 ]; then
  echo "no copyright files under $dir/share" >&2
  exit 1
fi

section "OpenMoji (the app icon)"
cat <<'EOT'
The app icon is the pager emoji (U+1F4DF) from OpenMoji 17.0.0,
https://openmoji.org/library/emoji-1F4DF/

All emojis designed by OpenMoji - the open-source emoji and icon project.
License: CC BY-SA 4.0, https://creativecommons.org/licenses/by-sa/4.0/

Changes: the drawing is cropped (viewBox 9 9 54 54 instead of 0 0 72 72)
and rendered as a Windows .ico. The icon, as changed, is licensed
CC BY-SA 4.0 too. Its source is in the lcd-notifications repository,
resources/icon/.

EOT
cat resources/icon/LICENSE-CC-BY-SA-4.0.txt

section "Noto fonts (Chinese, Japanese and Latin characters on the CFA835)"
cat <<'EOT'
The app draws characters on the CFA835 from 1-bit bitmaps of these fonts
(resources/fonts/noto-cjk.bin in the lcd-notifications repository):

  Noto Sans CJK HK, TC, SC and JP Medium, version 2.004
  Noto Sans Mono CJK HK, TC, SC and JP Bold, version 2.004
    (c) 2014-2021 Adobe (http://www.adobe.com/), with Reserved Font Name
    "Source"; https://github.com/notofonts/noto-cjk
  Noto Sans Mono Bold, version 2.015
    Copyright 2022 The Noto Project Authors;
    https://github.com/notofonts/latin-greek-cyrillic

All are licensed under the SIL Open Font License 1.1:

EOT
cat resources/fonts/LICENSE-OFL-1.1.txt
