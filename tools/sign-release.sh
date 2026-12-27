#!/bin/sh
# Signs a release with the owner's code-signing certificate and replaces the
# draft release's files with the signed ones (docs/signing.md). Run it in Git
# Bash on Windows, from anywhere in the repository, with SimplySign Desktop
# connected (or a test certificate in the store).
#
#   tools/sign-release.sh <version> <thumbprint> [--test-install]
#   tools/sign-release.sh <version> <thumbprint> --from-run <run-id> [--test-install]
#
# <thumbprint> is the certificate's SHA-1 thumbprint, as PowerShell shows it.
# For each of x64 and ARM64 it:
#   1. downloads the zip the release workflow built (unsigned-*.zip on the
#      draft release v<version>), and checks its attestation: built by this
#      repository's release.yml, on GitHub's runners, from tag v<version>;
#   2. signs and timestamps the .exe inside it, and zips it again;
#   3. builds the installer from the same files, signing its uninstaller and
#      itself, and checks every signature;
# then writes SHA256SUMS, uploads all of it to the draft and removes the
# unsigned zips. It leaves publishing to you.
#
# --from-run <run-id> takes the zips from a Release workflow run (a dry run
# from Actions, say) instead, checks only that release.yml built them, and
# uploads nothing: the signed files stay in build/release-<version>/. Use it
# with a test certificate to try the whole thing.
#
# --test-install also installs, upgrades and uninstalls the installer for this
# PC's architecture (.github/scripts/test-installer.sh). That closes and
# uninstalls your own installed copy at the end; your settings stay.
#
# It never asks for, stores or prints a PIN or one-time code: SimplySign does
# that itself. LCDN_TIMESTAMP_URL overrides Certum's timestamp server,
# SIGNTOOL the path to signtool.exe and NSIS_HOME where NSIS is.
set -eu

repo=kench/lcd-notifications
workflow=$repo/.github/workflows/release.yml
timestamp=${LCDN_TIMESTAMP_URL:-http://time.certum.pl}
archs="x64 arm64"

usage() {
  sed -n '7,8p' "$0" | sed 's/^# *//' >&2
  exit 2
}

fail() {
  echo "sign-release: $*" >&2
  exit 1
}

[ $# -ge 2 ] || usage
version=$1
thumbprint=$(printf '%s' "$2" | tr -d ' :' | tr 'a-f' 'A-F')
shift 2
run=
test_install=false
while [ $# -gt 0 ]; do
  case $1 in
    --from-run)
      [ $# -ge 2 ] || usage
      run=$2
      shift 2
      ;;
    --test-install)
      test_install=true
      shift
      ;;
    *) usage ;;
  esac
done

case $version in
  *[!0-9.]* | .* | *. | *..* | '') fail "not a version: $version (like 0.5.0)" ;;
esac
case $thumbprint in
  *[!0-9A-F]* | '') fail "not a thumbprint: $thumbprint (40 hex digits)" ;;
esac
[ ${#thumbprint} -eq 40 ] || fail "not a thumbprint: $thumbprint (40 hex digits)"
case $run in
  *[!0-9]*) fail "not a run ID: $run" ;;
esac
case "$(uname -s)" in
  MINGW* | MSYS*) ;;
  *) fail "run this in Git Bash on Windows" ;;
esac

cd "$(dirname "$0")/.."
tag=v$version
work=build/release-$version
out=$work/out

# Windows tools get Windows paths, and Git Bash mustn't rewrite their /options.
winpath() { cygpath -w "$1"; }
powershell() {
  MSYS_NO_PATHCONV=1 powershell.exe -NoProfile -NonInteractive -Command "$1"
}

command -v gh >/dev/null || fail "needs the GitHub CLI (gh), signed in"
signtool=${SIGNTOOL:-$(ls -d "/c/Program Files (x86)/Windows Kits/10/bin/"*/x64/signtool.exe 2>/dev/null |
  sort -V | tail -n 1)}
[ -n "$signtool" ] && [ -f "$signtool" ] ||
  fail "no signtool.exe: install the Windows SDK's signing tools, or set SIGNTOOL"
[ -f "${NSIS_HOME:-C:/Program Files (x86)/NSIS}/makensis.exe" ] ||
  fail "no makensis.exe: install NSIS, or set NSIS_HOME"
# Windows' own tar (bsdtar) writes zips with / in their paths, as the format
# requires. Windows PowerShell's Compress-Archive writes \, which other
# systems' tools misread; Git Bash's tar can't write zips.
bsdtar=$(cygpath -u "${SYSTEMROOT:-C:\Windows}")/System32/tar.exe
[ -f "$bsdtar" ] || fail "no $bsdtar (Windows 10 1803 or later has it)"

if [ -n "$run" ]; then
  echo "Signing $version from run $run (nothing will be uploaded)"
else
  draft=$(gh release view "$tag" --repo "$repo" --json isDraft -q .isDraft 2>/dev/null) ||
    fail "no release $tag: push the tag and wait for the Release workflow"
  [ "$draft" = true ] || fail "$tag is already published"
  echo "Signing the draft release $tag"
fi

rm -rf "$work"
mkdir -p "$work" "$out"

# The batch file makensis runs on what it builds, and this script on the .exe.
sign_cmd=$work/sign.cmd
printf '@"%s" sign /sha1 %s /fd sha256 /tr %s /td sha256 /d "LCD Notifications" /du https://github.com/%s %%1\r\n' \
  "$(winpath "$signtool")" "$thumbprint" "$timestamp" "$repo" >"$sign_cmd"
sign() {
  cmd //c "$(cygpath -wsa "$sign_cmd")" "$(winpath "$1")" >/dev/null ||
    fail "couldn't sign $1 (is SimplySign Desktop connected?)"
}
verify() {
  MSYS_NO_PATHCONV=1 "$signtool" verify /pa /q "$(winpath "$1")" ||
    fail "$1's signature doesn't verify (a test certificate must be trusted: docs/signing.md)"
}

# The PE header's machine type (as in ci.yml): 8664 x64, aa64 ARM64.
machine() {
  pe=$(od -An -tu4 -j 60 -N 4 "$1" | tr -d ' ')
  od -An -tx1 -j "$((pe + 4))" -N 2 "$1" | tr -d ' \n'
}

for arch in $archs; do
  name=lcd-notifications-$version-windows-$arch
  zip=$work/unsigned-$name.zip
  echo "== $arch"

  echo "Download and check the attestation"
  if [ -n "$run" ]; then
    gh run download "$run" --repo "$repo" --name "lcd-notifications-windows-$arch" --dir "$work/run-$arch" ||
      fail "run $run has no lcd-notifications-windows-$arch artifact"
    cp "$work/run-$arch/$name.zip" "$zip" || fail "run $run didn't build $name.zip"
    set -- --signer-workflow "$workflow"
  else
    gh release download "$tag" --repo "$repo" --pattern "unsigned-$name.zip" --dir "$work" ||
      fail "the draft has no unsigned-$name.zip"
    set -- --signer-workflow "$workflow" --source-ref "refs/tags/$tag"
  fi
  if ! result=$(gh attestation verify "$zip" --repo "$repo" --deny-self-hosted-runners "$@" 2>&1); then
    printf '%s\n' "$result" >&2
    fail "$zip wasn't built by release.yml as expected: not signing it"
  fi

  echo "Sign the app"
  powershell "Expand-Archive -LiteralPath '$(winpath "$zip")' -DestinationPath '$(winpath "$work/$arch")'"
  dir=$work/$arch/$name
  exe=$dir/lcd-notifications.exe
  [ -f "$exe" ] || fail "$zip has no $name/lcd-notifications.exe"
  case $arch in
    x64) want=6486 ;;
    arm64) want=64aa ;;
  esac
  [ "$(machine "$exe")" = "$want" ] || fail "$exe isn't $arch"
  sign "$exe"
  verify "$exe"
  if [ "$arch" = x64 ]; then
    got=$("$exe" --version | tr -d '\r')
    [ "$got" = "lcd-notifications $version" ] || fail "the signed app says: $got"
  fi
  rm -f "$out/$name.zip"
  MSYS_NO_PATHCONV=1 "$bsdtar" -a -c -f "$(winpath "$out/$name.zip")" -C "$(winpath "$work/$arch")" "$name" ||
    fail "couldn't zip $dir"
  entries=$(MSYS_NO_PATHCONV=1 "$bsdtar" -t -f "$(winpath "$out/$name.zip")") || fail "couldn't read $out/$name.zip"
  case $entries in
    *'\'*) fail "$out/$name.zip has \\ in its paths" ;;
  esac
  printf '%s\n' "$entries" | grep -qx "$name/lcd-notifications.exe" ||
    fail "$out/$name.zip has no $name/lcd-notifications.exe"

  echo "Build and sign the installer"
  SIGN_SCRIPT=$sign_cmd .github/scripts/build-installer.sh "$version" "$dir" "$out/$name-setup.exe" "$arch"
  verify "$out/$name-setup.exe"
done

if [ "$test_install" = true ]; then
  case "${PROCESSOR_ARCHITEW6432:-${PROCESSOR_ARCHITECTURE:-}}" in
    ARM64) here=arm64 ;;
    *) here=x64 ;;
  esac
  echo "== Test the $here installer (this uninstalls your installed copy at the end)"
  .github/scripts/test-installer.sh "./$out/lcd-notifications-$version-windows-$here-setup.exe" "$version"
fi

(cd "$out" && sha256sum lcd-notifications-*.zip lcd-notifications-*-setup.exe >SHA256SUMS)
echo "== Signed"
cat "$out/SHA256SUMS"

if [ -n "$run" ]; then
  echo "Not uploaded (--from-run): the files are in $out"
  exit 0
fi

echo "== Upload to the draft"
gh release upload "$tag" --repo "$repo" --clobber \
  "$out"/lcd-notifications-*.zip "$out"/lcd-notifications-*-setup.exe "$out/SHA256SUMS"
for arch in $archs; do
  gh release delete-asset "$tag" "unsigned-lcd-notifications-$version-windows-$arch.zip" \
    --repo "$repo" --yes
done
echo "Check the draft, then publish it:"
echo "  $(gh release view "$tag" --repo "$repo" --json url -q .url)"
echo "  gh release edit $tag --repo $repo --draft=false"
