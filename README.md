# LCD Notifications

A Windows notification-area app that drives a Crystalfontz **CFA635** (20×4
character LCD, six-key keypad, four two-colour LEDs) over USB, to show your
own messages and the state of OBS Studio, and to control OBS from the keypad.

## Status

Skeleton (version 0.1.0). It has:

- The CFA635 packet protocol in portable C++: CRC, packet encoding, a parser
  that resynchronises after bad bytes, and builders for text, LEDs, ping and
  key reports (`src/cfa635/`, with unit tests).
- A Windows tray app with a Quit menu and its own icon
  (`src/windows/main.cc`). It doesn't open the display yet.

## Roadmap

1. **Display connection:** find the CFA635's virtual COM port (SetupAPI,
   confirmed with the Get Version command), a serial worker thread with
   overlapped I/O, one command in flight with a 250 ms timeout and retries,
   reconnect on unplug and after sleep.
2. **Custom messages:** presets in `settings.json`, picked from the tray menu,
   and a `lcdctl` command that sends a message over a named pipe (for
   scripts, Stream Deck and Task Scheduler).
3. **OBS Studio:** obs-websocket 5 (`ws://localhost:4455`) with
   password authentication (password in Windows Credential Manager), stream
   and recording state on the display and LEDs, and start/stop from the
   keypad with a confirmation step.

## Building

Needs CMake 3.31 or newer, Ninja, a C++20 compiler and Git. vcpkg is fetched
into `vendor/vcpkg` at the commit `vcpkg.json` names (`builtin-baseline`).

```bash
tools/fetch-vcpkg.sh
cmake --preset=default
cmake --build build
ctest --test-dir build --output-on-failure
```

The tray app is built only on Windows. On Windows, run the commands above in
Git Bash, or use the CI preset (Visual Studio 2026):

```bash
cmake --preset=ci-windows
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On macOS and Linux this builds and tests the portable core only.

## Releases

Pushing a tag `v<version>` (the version in `CMakeLists.txt`'s `project()`)
on `main` publishes a GitHub release with
`lcd-notifications-<version>-windows-x64.zip` (one statically linked `.exe`,
this README, the license and the third-party notices) and `SHA256SUMS`.

## License

Apache License 2.0; see [LICENSE](LICENSE). The app icon is OpenMoji's
pager emoji, cropped, under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/):
all emojis designed by [OpenMoji](https://openmoji.org/) – the open-source
emoji and icon project. See [resources/icon/README.md](resources/icon/README.md).
