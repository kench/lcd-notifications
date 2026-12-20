#!/bin/sh
# Puts vcpkg in vendor/vcpkg at the commit vcpkg.json's "builtin-baseline"
# names (a vcpkg release tag's commit), and bootstraps it. That commit is both
# the tool and the port versions, so a Dependabot bump of the baseline updates
# everything at once.
#
# Run from anywhere (CI runs it on Linux and in Git Bash on Windows). Only that
# one commit is fetched; run it again after the baseline changes.
set -eu

cd "$(dirname "$0")/.."
sha=$(sed -n 's/.*"builtin-baseline": *"\([0-9a-f]\{40\}\)".*/\1/p' vcpkg.json)
if [ -z "$sha" ]; then
  echo "vcpkg.json has no builtin-baseline" >&2
  exit 1
fi

dir=vendor/vcpkg
if [ ! -d "$dir/.git" ]; then
  mkdir -p "$dir"
  git -C "$dir" init -q
  git -C "$dir" remote add origin https://github.com/microsoft/vcpkg.git
fi

current=$(git -C "$dir" rev-parse -q --verify HEAD 2>/dev/null || true)
if [ "$current" != "$sha" ]; then
  echo "vcpkg: fetching $sha"
  git -C "$dir" fetch -q --depth 1 origin "$sha"
  git -C "$dir" -c advice.detachedHead=false checkout -q --force FETCH_HEAD
  rm -f "$dir/vcpkg" "$dir/vcpkg.exe"
fi

case "$(uname -s)" in
  MINGW* | MSYS* | CYGWIN*)
    [ -f "$dir/vcpkg.exe" ] ||
      cmd //c "$(cygpath -w "$dir/bootstrap-vcpkg.bat")" -disableMetrics
    ;;
  *)
    [ -f "$dir/vcpkg" ] || "$dir/bootstrap-vcpkg.sh" -disableMetrics
    ;;
esac
echo "vcpkg: $(git -C "$dir" rev-parse HEAD) in $dir"
