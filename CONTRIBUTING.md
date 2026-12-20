# Contributing

## Code style

The code follows the [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html)
in **C++20**, the same rules as Boson.

Formatting is checked with **clang-format 23.1.8** (Apple's `clang-format` is
a fork and formats differently, so don't use it):

```bash
pip install clang-format==23.1.8
git ls-files '*.cc' '*.h' | xargs clang-format -i
```

CI also checks:

- **Warnings:** `-Wall -Wextra -Wpedantic` (GCC, Clang) or `/W4` (MSVC) are
  errors in CI (`LCDN_WARNINGS_AS_ERRORS`); local builds only warn.
- **clang-tidy 23.1.7** with `.clang-tidy`, on every source except
  `src/windows/`, in the Linux job. Configure first, so
  `build/compile_commands.json` exists:

  ```bash
  pip install clang-tidy==23.1.7
  git ls-files 'src/*.cc' 'test/*.cc' | grep -v '^src/windows/' | xargs clang-tidy -p build
  ```

  On macOS, add `--extra-arg=-isysroot$(xcrun --show-sdk-path)` so PyPI's
  clang-tidy finds the standard headers.
- **Header guards:** `tools/check-header-guards.py`: `src/cfa635/packet.h`
  uses `LCDN_SRC_CFA635_PACKET_H_`.
- **Coverage:** at least 90% of the lines in `src/` (without `src/windows/`),
  measured by gcovr in the Linux job.

### Project rules on top of the guide

- File names use dashes (`cfa635-packet.cc`), `.cc` and `.h`.
- `#define` header guards named after the path, not `#pragma once`.
- **No exceptions.** Use nlohmann/json's non-throwing parse
  (`json::parse(text, nullptr, false)` and `is_discarded()`), and report
  errors with return values (`bool`, `std::optional`, small result types).
- No modules or `std::views` pipelines; concepts sparingly.
- Code in `src/` outside `src/windows/` is portable and goes in `lcdn_core`:
  no Windows headers, so it's built, tested and measured on Linux. Hide
  platform APIs (the serial port, the clock) behind small interfaces so
  tests can script them.
- File-local code goes in an anonymous namespace. Globals must be trivially
  destructible (prefer `constexpr`).

## Tests

Plain executables using `assert`. Start each test file with `#undef NDEBUG`
so the asserts run in every build type, and register it in the `foreach`
in `CMakeLists.txt`.

## Dependencies

vcpkg in manifest mode: `vcpkg.json` lists the ports and pins them with
`builtin-baseline`, which is also the vcpkg commit `tools/fetch-vcpkg.sh`
checks out. The baseline is always the commit of a **vcpkg release tag**
(such as `2026.10.16`), not a commit on vcpkg's master branch: Dependabot
only follows release tags, and from a master commit it would "update" back
to the latest release. Dependabot checks weekly and opens a pull request
when vcpkg publishes a release.

When the ports or the version change (a Dependabot bump included),
regenerate the SBOM in the same pull request (the SBOM workflow checks it):

```bash
cmake --preset=default
.github/scripts/sbom.sh
```

## Commits and pull requests

- [Conventional Commits](https://www.conventionalcommits.org/) for every
  commit and PR title, with an optional scope: `feat(obs): …`,
  `fix(cfa635): …`, `ci: …`. CI checks them
  (`.github/scripts/check-conventional-commit.sh`).
- Work on a branch and open a pull request; CI runs on every one.

## Releasing

1. In a pull request, bump `project(LcdNotifications VERSION …)` in
   `CMakeLists.txt` and `version-semver` in `vcpkg.json`, and regenerate
   `sbom.cdx.json`.
2. After it merges and CI passes on `main`, tag the merge commit and push
   only that tag: `git tag v0.2.0 <sha>` and `git push origin v0.2.0`.
3. The Release workflow checks that the tag matches the version and is on
   `main`, builds and tests on Windows, builds the installer and tests it
   (install, upgrade, uninstall), and publishes the GitHub release.
   Never move or re-push a tag.
