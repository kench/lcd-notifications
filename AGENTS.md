# AGENTS.md

Notes for coding agents. What the app is and its roadmap are in
[README.md](README.md); the style and workflow rules are in
[CONTRIBUTING.md](CONTRIBUTING.md). Read both before changing code.

## Layout

| Path | Purpose |
| --- | --- |
| `src/cfa635/crc.*` | `Crc16()`: CRC-16/X-25, as the CFA635 datasheet's algorithm. |
| `src/cfa635/packet.*` | `Packet`, `Encode()`, command builders (`SendDataToLcd`, `SetGpio`, `SetLed`, `Ping`…), `ParseKeyActivity()`, and `PacketParser`, which resynchronises after bad bytes. |
| `src/cfa635/session.*`, `transport.h` | `Transport` (a byte stream: the serial port, or a fake), and `Session`: one command in flight, 250 ms timeout, 3 tries, reports handed to a callback. |
| `src/cfa635/identify.*` | `IsCfa635HardwareId()` (which USB serial ports may be a CFA635) and `Identify()` (Get Version must start with `CFA635:`). |
| `src/cfa635/screen.*` | `FitRow()` (UTF-8 to a 20-byte row, `?` for anything not printable ASCII) and `Diff()` (the writes that turn one screen into another). |
| `src/display-worker.*` | `DisplayWorker`: a thread that opens the display through an injected opener, sends only what changed, pings when idle, reconnects every 2 s, and reports connections and keys. On a CFA835, `SetFrame()` shows a frame instead of the rows (the whole frame, then changed strips; back to text clears the screen; while frames keep changing it polls every 2 ms, not 50, so each goes out at once). The app draws Now Playing as a frame (`MediaPanel::Draw()`, or its text rows if the CJK font didn't load); the other pages stay text. |
| `src/obs/sha256.*`, `base64.*` | SHA-256 and Base64 for obs-websocket's authentication string (no TLS library to borrow them from). |
| `src/obs/protocol.*` | obs-websocket 5 messages: `AuthenticationString()`, `IdentifyMessage()`, `RequestMessage()`, and `ParseMessage()` into typed results (never throws). |
| `src/obs/client.*` | `obs::Client`: ixwebsocket connection to OBS, identify, stream/record state, requests; reconnects except after a refused password (4009) or 4010/4011. |
| `src/cfa635/ascii.*` | `DecodeUtf8()`, and `FoldToAscii()`: UTF-8 to printable ASCII (accents dropped, `?` for the rest). |
| `src/cfa635/charset.*` | `ToCgrom()`: UTF-8 to the display's character set (its CGROM; `FoldToAscii()` for what it lacks), and `CharsetTestRows()` (tray menu: Character test). `FitRow()` uses it. |
| `src/cfa635/graphics.*` | CFA835 images (command 40 subcommand 2): `Image` (one byte per pixel, only `kPaper` 0x00 and `kInk` 0xFF), `ImageFromBits()`, `SendImage()`, `HasGraphics()` and `IsStreamSafe()`. `Session::SendWithStream()` sends the pixels raw after the command, once. |
| `src/cfa635/frame.*`, `cgrom-font.inc` | `Frame`: the 240x64 text grid as pixels; `DrawText()` (the CGROM's 5x8 dots, 2x2 pixels each, as text mode shows them; `DrawTextAt()` anywhere), `DrawBits()`, `FrameFromScreen()`, `WholeFrame()` and `FrameChanges()` (one image per run of changed 16 px bands, so a 32 px title moves at once). The font is decoded from the CFA835 datasheet's figure 12 (its 0x?8 column was read one dot row low and moved up). |
| `src/cfa635/cjk-font.*` | `CjkFont`: `Load()` checks `noto-cjk.bin` (every size, index, width and the code points' order) and `Find()`s a glyph by region and code point, 16 or 32 px; `DrawLine()` / `LineWidth()` lay out UTF-8 by each glyph's own width (`?` for what's missing); `SplitLine()` cuts it into pieces that fit, after spaces where it can, keeping opening marks (《 【 （) off a piece's end and closing ones (》 】 ， 。) off its start. A character outside the region's set comes from the next region that has it (Hong Kong, Taiwan, China, Japan). `HasKana()`: hiragana or katakana. |
| `resources/fonts/` | `noto-cjk.bin`, from `tools/make-cjk-font.py` (regenerate, don't edit; its docstring has the format). Noto Sans CJK and Noto Sans Mono, OFL 1.1: keep `README.md`, `LICENSE-OFL-1.1.txt` and the notice in `third-party-notices.sh` and the font components in `sbom.sh` in step with the fonts. The app embeds it as `LCDN_IDR_CJK_FONT` (RCDATA); tests read the file (`test/font-file.h`). |
| `src/graphics-test.*` | Tray menu: Graphics test, a frame in the mixed layout (32 px title, 16 px line, status row), drawn from `CjkFont`. |
| `src/chinese-forms.*` | `ChineseForms` (the tray menu's "Chinese characters": Automatic, Hong Kong, Taiwan, Simplified), its saved names, and `ChineseRegion()` / `RegionForCountry()` (Automatic: HK and MO Hong Kong, TW Taiwan, CN, SG and MY simplified, JP Japan, else Hong Kong). |
| `src/media/now-playing.*` | `NowPlaying` (what Windows says is playing), `PlayerName()`, `PositionAt()`, `FormatTime()`, `MediaSummary()` (tooltip). |
| `src/media-panel.*` | `Marquee()` (scrolling rows) and `MediaPanel`: the Now Playing page's rows (`Render()`), its frame for a CFA835 (`Draw()`: 32 px title, 16 px artist · album, the status row 2 px below text mode's so it clears the line above; text too long shows in screen-wide pieces from `cfa635::SplitLine()`, `kPageTime` each, because the CFA835's LCD smears moving text), and its keys (Enter play/pause, Up previous, Down next). Its Chinese characters take `chinese`'s forms, Japan's if the track has kana (`cfa635::HasKana()`). |
| `src/pager.*` | `Pager`: Now Playing or OBS; Left/Right switch, OBS comes up while streaming or recording. |
| `src/obs-panel.*` | `RenderObs()` (rows, LEDs 1-3), `ObsSummary()` (tooltip), and `ObsPanel`: keypad prompts that need Enter to confirm. |
| `src/options.*` | `ParseQuitAfterMs()` and `kQuitAfterMsEnv` (`LCDN_QUIT_AFTER_MS`): the app quits on its own after that long. Tests and CI use it. |
| `src/windows/main.cc` | The Windows app: hidden window, tray icon, menu, single-instance mutex, `--version`, and the `DisplayWorker` (status in the tooltip and menu). Windows only, not in `lcdn_core`, not clang-tidied. |
| `src/windows/media-watcher.*` | `MediaWatcher`: C++/WinRT, `Windows.Media.Control`'s current session on its own thread, and the keypad's commands to it. |
| `src/windows/serial-port.*` | `SerialPort`: a COM port with overlapped I/O as a `Transport`. |
| `src/windows/obs-settings.*` | OBS settings: host/port in `HKCU\Software\LcdNotifications\OBS`, password in Credential Manager (`LcdNotifications:OBS`), and the dialog (`app.rc`). |
| `src/windows/display-finder.*` | SetupAPI: the ports whose hardware IDs pass `IsCfa635HardwareId()`, opened and identified in turn. Never opens other serial ports. |
| `src/windows/app.rc`, `resource.h` | Resources: the app icon (`LCDN_IDI_APP`), loaded at the DPI's size with `LoadIconMetric`. |
| `resources/icon/` | The icon: OpenMoji's pager (CC BY-SA 4.0, attribution required), the cropped `icon.svg`, and `app.ico` from `tools/make-icon.py` (resvg + Pillow; regenerate and commit it after changing the SVG). |
| `src/windows/app.manifest` | Per-monitor DPI awareness, UTF-8 code page, Common Controls 6. |
| `test/` | Unit tests, plain `assert`. `fake-cfa635.h` is a pretend display (answers, refusals, silence, unplugging) for session and worker tests; `obs-client.cc` runs a pretend OBS on a local ixwebsocket server. |
| `tools/fetch-vcpkg.sh` | Clones vcpkg at `vcpkg.json`'s `builtin-baseline` into `vendor/vcpkg` (ignored by git) and bootstraps it. |
| `tools/check-header-guards.py` | Header guard check (CI's format job). |
| `.github/workflows/ci.yml` | Conventional Commits (PRs), format, Linux (core build, clang-tidy, tests, 90% line coverage), Windows (app build, tests, `--version`, installer), Windows ARM64 (`windows-11-arm`: app build, tests, `--version`, the PE machine type, installer). |
| `.github/workflows/release.yml` | On a `v*` tag: checks it against `CMakeLists.txt` and `main`, builds on Windows x64 and ARM64 (a matrix; each reads its CI job's vcpkg cache), builds and tests each installer, attests the zips, and puts them on a **draft** release as `unsigned-*.zip`. Run by hand (`workflow_dispatch`), it's a dry run: build, test and package both from any branch, keep them as artifacts, check no tag, publish nothing. |
| `tools/sign-release.sh`, `docs/signing.md` | Signing, by hand on the owner's Windows PC (Certum SimplySign needs a one-time code, so CI can't): checks the draft's attestations, signs each `.exe` (signtool, by thumbprint), builds and signs the installers, writes SHA256SUMS, replaces the draft's files. `--from-run` signs a workflow run's files and uploads nothing (for a test certificate). |
| `packaging/windows/installer.nsi` | The NSIS installer: per user (no admin), `%LOCALAPPDATA%\Programs\LCD Notifications`, Start menu shortcut, Settings > Apps entry; closes the running app (WM_CLOSE to its window class) before upgrading or uninstalling. `ARCH` (x64 or arm64) names the output and picks the check: the arm64 one needs `${IsNativeARM64}`. Both install to the same place and key, so one replaces the other. `SIGN_SCRIPT` (a batch file, no spaces in its path) signs the uninstaller and the installer as makensis builds them. |
| `.github/workflows/sbom.yml` | Checks `sbom.cdx.json` is current on PRs that change dependencies or the version. |
| `.github/scripts/` | Commit-subject check, SBOM generator, third-party notices for releases, `build-installer.sh` and `test-installer.sh` (silent install, upgrade over a running copy, uninstall). |
| `src/windows/chinese-forms-setting.*` | The "Chinese characters" setting in `HKCU\Software\LcdNotifications` (`ChineseCharacters`), and `WindowsCountry()` (`GetUserDefaultGeoName`, read again on `WM_SETTINGCHANGE`). |
| `src/windows/autostart.*` | "Start at sign-in": the `LCD Notifications` value in HKCU's `Run` key (the installer uses the same name). |

## CFA635 facts (datasheet CFA635-xxx-KU, 2018-05-23, firmware u2.6)

- USB virtual COM port; Windows loads the driver itself. Baud rate doesn't matter on USB (command 33 is a no-op).
- Packet: type (top 2 bits: 00 command, 01 response, 10 report, 11 error; low 6 bits: code), length 0-22, data, CRC LSB first.
- One command at a time: wait for its response (type `0x40 | code`) or error (`0xC0 | code`), up to 250 ms, then retry. Key reports (`0x80`, data 1-6 press, 7-12 release: up, down, left, right, enter, exit) arrive in between.
- LEDs are GPO 5-12 via command 34: LED n (0 = top) green die `11 - 2n`, red die `12 - 2n`, value 0-100 (PWM).
- Command 4 (store boot state) writes flash: only when the user asks.
- USB hardware IDs: `VID_223B&PID_0005` on the owner's display, a CFA835 (Device Manager: "Crystalfontz CFA835-USB"). Any `VID_223B` (Crystalfontz) counts, since third-party driver lists also give `PID_000B` and `PID_0002`; `VID_0403&PID_FC0D` (FTDI) is older hardware, also from those lists. The port must answer Get Version either way.

- **The CGROM isn't ASCII** (both models, the same table: CFA635 figure 10, CFA835 figure 12). 0x24 is ¤, 0x40 ¡, 0x5B-0x5F Ä Ö Ñ Ü §, 0x60 ¿, 0x7B-0x7F ä ö ñ ü à; `$ @ [ \ ] ^ _ { | } ~` are at 0xA2, 0xA0, 0xFA-0xFC, 0x1D, 0xC4, 0xFD-0xFF and 0xCE, and there's no backtick. 0x00-0x0F are the 8 user-defined characters (command 9), twice. Send text through `ToCgrom()`, never raw.

## CFA835 (datasheet 2025-05-05, hardware h2v0, firmware f1v7)

The owner's display. Same packets, CRC, error type (`0xC0 | code`), text (31: column 0-19, row 0-3, 1-20 characters), clear (6), key masks (23), key reports (`0x80`, 1-12) and LED GPIOs (34: 5-12, LED 0 green at power-on) as the CFA635, so `src/cfa635/` serves both. Differences that matter here:

- Get Version (1, "Get Module Information") answers `CFA835:hX.X,fY.Y`; `Identify()` accepts both prefixes.
- It answers within **500 ms**, not 250: `SessionOptions` waits 500.
- Packets can carry up to 124 data bytes (ping, flash, graphics). `PacketParser` still drops anything over 22, which is fine while the app sends nothing that gets a longer answer.
- Command 4 (store boot state) writes flash here too: only when the user asks. Command 5 restarts or powers off the module (or, with an ATX cable, the PC): never send it unasked.
- Graphics: 244x68, 16 shades. Command 40 subcommand 2 (x, y, width, height) is followed by the pixels raw, not in packets and without a CRC, within 500 ms; the answer comes once they're all in. Text mode's cells are 12x16 pixels. **Stream only 0x00 and 0xFF**: no run of those bytes parses as a packet (a length of 0xFF is too long; a length of 0 needs CRC bytes 47 0F or 87 F0), so pixels misread as packets can't become command 4 or 5. Grey and RLE would lose that; `IsStreamSafe()` guards it. Never send command 40 to a CFA635 (`OpenedDisplay::graphics`). Seen on the owner's CFA835 (Graphics test, December 2026): the text grid is 20x4 cells of 12x16 from pixel (2, 2) (`kTextLeft`, `kTextTop`); **any command 31 write redraws the whole grid**, blank cells included, erasing images in it (pixels outside it stay); 0x00 shows lit like text and 0xFF as the background on that negative (blue) display, so `kInk` is 0x00. So a page with images can't also use text: the time ticking on the status row would erase them.

## obs-websocket 5 facts (docs/generated/protocol.md in obsproject/obs-websocket)

- Messages are `{"op": n, "d": {...}}`: Hello 0, Identify 1, Identified 2, Event 5, Request 6, RequestResponse 7. Subprotocol `obswebsocket.json`. Nothing but one Identify may be sent before Identified (else close 4007).
- Authentication: `base64(sha256(base64(sha256(password + salt)) + challenge))`, standard padded Base64.
- Subscriptions used: General (1, for ExitStarted) and Outputs (64, StreamStateChanged / RecordStateChanged with `outputActive` and `outputState` "OBS_WEBSOCKET_OUTPUT_…").
- Close codes: 4009 wrong password, 4010 unsupported RPC version, 4011 session invalidated ("must not automatically reconnect"). The client stops retrying after these until the settings change.
- Never log, print or show the password; the dialog doesn't read it back.

## Traps

- **Windows-only code isn't seen by the Linux job.** clang-tidy and coverage skip `src/windows/`; only MSVC `/W4 /WX` checks it. Keep logic out of it, in `lcdn_core`, where tests reach it.
- **ixwebsocket is built without TLS** (`"default-features": false`): obs-websocket only speaks `ws://`. Turning TLS on adds mbedTLS on Windows and OpenSSL on Linux. Boson uses 13.0.0 (an override, to match its Flatpak); this repo takes whatever the release baseline has.
- **Static linking on Windows:** `CMakeLists.txt` picks the `x64-windows-static` triplet and the static MSVC runtime before `project()`. A new port must build statically.
- **The vcpkg baseline is a release tag's commit** (`2026.10.16` now: ixwebsocket 12.0.1, which needs zlib). Dependabot follows release tags only; a master commit makes it propose a downgrade to the latest release (that was PR #2). Need a port newer than the latest release? Discuss it first: it means leaving Dependabot's updates.
- **vcpkg binary caches** are keyed on `vcpkg.json` per job (`vcpkg-linux-…`, `vcpkg-windows-…`); the release and SBOM workflows only read them.
- Clang's `-Wmissing-designated-field-initializers` (via clang-tidy): name every field in a designated initializer, `Packet{.type = 0x80, .data = {}}`. A braced initializer inside `assert()` needs extra parentheses.
- clang-format sorts a test's own header (`options.h` for `test/options.cc`) first; `#undef NDEBUG` stays the first line.
- **The icon is CC BY-SA 4.0, not Apache-2.0.** Keep the OpenMoji attribution in `resources/icon/README.md`, the README and `THIRD-PARTY-NOTICES.txt` (`.github/scripts/third-party-notices.sh`). A changed icon stays CC BY-SA 4.0 and must say what changed.
- **The installer is NSIS, not MSI**: WiX 6 and later come under the Open Source Maintenance Fee EULA (WiX 7 needs it accepted in the build), and the owner chose NSIS (zlib licence) instead. NSIS is pinned in CI (`NSIS_VERSION`, from Chocolatey) and in `release.yml`.
- The window class `LcdNotificationsTray` and the Run value name `LCD Notifications` are shared with `installer.nsi`: renaming either breaks upgrades or leaves a dead sign-in entry.
- In Git Bash, pass makensis and Windows tools `-D...` or `//S`, not `/D...` or `/S`: MSYS rewrites a leading `/` as a path.
- **C++/WinRT throws** (`winrt::hresult_error`, e.g. when a player quits mid-call): `media-watcher.cc` catches it in its loop, the one place exceptions are used. Keep WinRT calls there. Its headers come with the Windows SDK; the app links `windowsapp`.
- **CJK glyph widths come from the fonts**, not from the code point: Noto Sans Mono CJK's own Latin is only monospaced in ASCII (accented letters are proportional, much of Latin Extended-A full width), so Latin, Greek and Cyrillic come from Noto Sans Mono (0.6 em: 10 and 19 px); symbols in a region's character set (`· — “ ” …`) come from its CJK font, often full width.
- **Signing stays manual.** The certificate is the owner's, in Certum's cloud; each session needs the owner's one-time code. Never add a key, a PIN, a code or a `.pfx` to the repository, CI secrets or a command's arguments, and never sign a file `gh attestation verify` didn't accept.
- Runner images are pinned (`ubuntu-26.04`, `windows-2025-vs2026`), as in Boson; the `ci-windows` preset's generator must match the image's Visual Studio. `windows-11-arm` is a partner image and can't be pinned, and its README can lag (it listed Visual Studio 2022 when the image had 2026): match `ci-windows-arm64`'s generator to what the job's log shows. `CMakeLists.txt` picks `arm64-windows-static` for an ARM64 platform or developer prompt.
