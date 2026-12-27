# LCD Notifications

A Windows notification-area app that drives a Crystalfontz **CFA835** or
**CFA635** (20×4 text, six-key keypad, four two-colour LEDs) over USB, to show
what's playing (Spotify or any other player Windows knows of) and the state of
OBS Studio, and to control both from the keypad.

## Status

Version 0.4.1 shows what's playing and the state of OBS Studio:

- **Now Playing:** title, artist, album and time from whatever player
  Windows knows of (Spotify, a browser, VLC...), with play/pause and
  next/previous track from the keypad.
- **OBS Studio:** stream and recording state on the display and LEDs, and
  starting or ending either from the keypad (with Enter to confirm).
- **Characters:** accented letters and symbols in the display's own
  character set (see below).
- **Chinese and Japanese (CFA835):** Now Playing is drawn as pixels, with
  a large title over artist and album, in Hong Kong's, Taiwan's, simplified
  or Japanese forms (**Chinese characters** in the tray menu), and long
  text shown a page at a time.
- **Installer:** per user, no administrator prompt, and **Start at
  sign-in** in the tray menu; for x64, and for ARM64 (Windows on Arm).
- It finds the display by its USB hardware ID (no other serial port is
  opened), checks it answers as a CFA635 or CFA835, and finds it again after
  an unplug or sleep.

Your own messages come next (see the roadmap).

## Running it

Needs Windows 10 or 11 (64-bit) and the display on USB; Windows installs
its driver itself.

1. From the [Releases](https://github.com/kench/lcd-notifications/releases)
   page, download `lcd-notifications-<version>-windows-x64-setup.exe`
   (`...-windows-arm64-setup.exe` on Windows on Arm) and run it. It
   installs for your account only, with no administrator prompt, into
   `%LOCALAPPDATA%\Programs\LCD Notifications`, and adds a Start menu
   shortcut. Running a newer one upgrades it, closing the app first.
   From 0.4.1 the app and installer are signed (the publisher is in the
   file's **Properties → Digital Signatures**). Windows SmartScreen can
   still stop a new download until the certificate has built up a
   reputation: check the publisher under **More info**, then choose
   **Run anyway**.
2. It runs in the notification area (by the clock; it may be under the
   **^** arrow). Right-click the icon for the menu (what's playing, OBS's
   state, **Start at sign-in**, **OBS connection...**, **Chinese
   characters**, the **Character test** and **Graphics test**, and
   **Quit**).
3. To uninstall: **Settings → Apps → Installed apps → LCD Notifications**.
   Your settings stay, in `HKEY_CURRENT_USER\Software\LcdNotifications`
   and, for the OBS password, Credential Manager (`LcdNotifications:OBS`).

Without installing: the release's `...-windows-x64.zip` (or
`...-windows-arm64.zip`) holds the same `.exe`; unzip it anywhere and run it.
A silent install is `lcd-notifications-<version>-windows-x64-setup.exe /S`.
The x64 build also runs on Windows on Arm, emulated; installing either one
replaces the other.

If the tooltip keeps saying "Looking for the display", check Device Manager:
the display should be under **Ports (COM & LPT)**, and no other program
(such as Crystalfontz's cfTest) may have its port open.

## Roadmap

1. ~~**Display connection:**~~ done: the app finds the display's COM port by
   its USB hardware ID, checks it with Get Version, shows its name and status,
   lights the top LED green, and finds the display again after an unplug or
   sleep.
2. **Custom messages:** presets in `settings.json`, picked from the tray menu,
   and a `lcdctl` command that sends a message over a named pipe (for
   scripts, Stream Deck and Task Scheduler).
3. ~~**OBS Studio:**~~ done: see below.
4. ~~**Now Playing:**~~ done: see below.

## Now Playing

The display shows what Windows says is playing: the player in the media
panel by the volume flyout, whichever app it is (the Spotify app, a browser,
VLC, Media Player...). Nothing needs setting up and no account is used.

On a CFA835 it's drawn as pixels, so Chinese and Japanese titles show as
they should: the title large, artist and album below it, the time at the
bottom.

```
說好的幸福呢            (32 px)
周杰倫 · 魔杰座          (16 px)
▶ Spotify  1:23/3:45    (the display's own font)
```

Text too long for its line shows a screen-wide piece at a time, 3 seconds
each, breaking between words where it can: the display smears text that
moves, so it doesn't scroll.

Chinese characters are drawn differently in Hong Kong, Taiwan and mainland
China. **Chinese characters** in the tray menu picks whose forms to use:
**Hong Kong**, **Taiwan** or **Simplified**, or **Automatic**, which follows
Windows' region (Settings > Time & language > Language & region): Taiwan's
forms in Taiwan, simplified in mainland China, Singapore and Malaysia, Hong
Kong's elsewhere. A track with kana (hiragana or katakana) is Japanese and
takes Japan's forms, as does everything in Automatic with the region set to
Japan. A character a set lacks comes from another's, so simplified
characters still show with Hong Kong's forms, and the other way round.

A CFA635 has no graphics, so there it's four rows of text, in the display's
own character set (see [Characters](#characters)):

```
▶ Spotify  1:23/3:45
Halo
Beyoncé
I Am... Sasha Fierce
```

`▶` is playing, `||` paused. Text too long for its row scrolls.

From the keypad: **Enter** plays or pauses, **Up** goes back a track,
**Down** skips to the next, as far as the player allows.

**Left** and **Right** switch between Now Playing and OBS (when OBS is set
up). The OBS page comes up by itself when a stream or recording starts, and
Now Playing comes back when both have ended. OBS's LEDs show on both pages.

## Characters

The display has its own character set: ASCII, most Western European letters
(é, ü, ñ, å, ø, ß, Ç...), some Czech, Slovak and Turkish ones (š, ž, č, ř,
ğ, ş, ı), Greek capitals and a few lower case, and symbols such as ½ ± µ £
¥ “ ” ← → ▶ ♪ ♥. Other accented letters lose their accent (â is a), and
what has no form there (Japanese, Cyrillic, emoji...) shows as `?`, except
on a CFA835's Now Playing page, which draws Chinese, Japanese, Greek and
Cyrillic itself.

To check it on your display, choose **Character test** in the tray menu. For
30 seconds the display shows:

```
$@[\]^_{|}~ ok
ÄÖÜÅÆÇÉÑØß äöüåæçéñø
àáèêìíòóôùú ŠŽČřğşı
ΔΣΩαπ½±µ£¥ ▶♪♥→“”...
```

If a character looks wrong, please open an issue with a photo.

### Graphics test (CFA835)

On a CFA835 the Now Playing page is drawn as pixels, with Chinese and
Japanese characters the display's character set doesn't have: each region's
forms (Hong Kong, Taiwan, mainland China, Japan) from the Noto fonts, 16 and
32 px high, with Latin, Greek and Cyrillic from Noto Sans Mono. Choose **Graphics test** in the tray menu to see that layout on your
display for 30 seconds in Taiwan's forms, whatever is playing:

```
說好的幸福呢          (32 px, Noto Sans Mono CJK TC Bold)
周杰倫 · 魔杰座        (16 px, Noto Sans CJK TC Medium)
▶ Spotify  1:23/3:45  (the display's own font)
```

The pictures should be light on the blue display, like its text, with
nothing left at the edges afterwards; if not, please send a photo or open an
issue. A CFA635 has no graphics: there the test says so, and Now Playing
stays text.

The characters are bitmaps drawn from the fonts by `tools/make-cjk-font.py`;
the app ships the bitmaps, not the fonts. Fonts, versions and licences (SIL
Open Font License 1.1) are in [resources/fonts](resources/fonts/README.md).

## OBS Studio

The app connects to OBS Studio 28 or later through its WebSocket server, and
keeps trying while OBS isn't running.

1. In OBS: **Tools → WebSocket Server Settings**, tick **Enable WebSocket
   server**, and click **Show Connect Info** for the port and password.
2. In the app: right-click the tray icon, **OBS connection...**, and enter
   them. The password is kept in Windows Credential Manager
   (`LcdNotifications:OBS`), never in a file; the dialog never shows it again.
   Host and port are in `HKEY_CURRENT_USER\Software\LcdNotifications\OBS`.

The display then shows:

```
OBS connected
Stream LIVE 01:23:45
Record REC  00:10:02
Up:stream Down:rec
```

LED 1 is the stream and LED 2 the recording: red while on, amber while
starting, stopping, reconnecting or paused. LED 3 is green while connected to
OBS and red if OBS turned the password down; LED 0 stays green while the app
runs.

From the keypad, on the OBS page: **Up** asks to start (or end) the stream
and **Down** the recording; **Enter** confirms, **X** cancels, and the
question goes away by itself after 5 seconds.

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

On Windows on Arm, `--preset=ci-windows-arm64` builds for ARM64 instead; CI
builds and tests both, and their installers.

On macOS and Linux this builds and tests the portable core only.

## Releases

Pushing a tag `v<version>` (the version in `CMakeLists.txt`'s `project()`)
on `main` builds and tests a release and puts it on a draft. The owner signs
it on Windows with `tools/sign-release.sh` and publishes it
([docs/signing.md](docs/signing.md)). The release has, for x64 and ARM64 each,
`lcd-notifications-<version>-windows-<arch>.zip` (one statically linked
`.exe`, this README, the license and the third-party notices) and
`lcd-notifications-<version>-windows-<arch>-setup.exe`, all signed, plus
`SHA256SUMS`.
To try a release first, run the Release workflow by hand (**Actions →
Release → Run workflow**): it builds and tests the same files from that
branch as the run's artifacts, and publishes nothing.

## License

Apache License 2.0; see [LICENSE](LICENSE). The app icon is OpenMoji's
pager emoji, cropped, under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/):
all emojis designed by [OpenMoji](https://openmoji.org/) – the open-source
emoji and icon project. See [resources/icon/README.md](resources/icon/README.md).
