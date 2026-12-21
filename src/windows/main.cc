// The Windows app: a notification-area (tray) icon with a menu. It owns no
// visible window; a hidden one receives the icon's messages.
//
// A DisplayWorker keeps the CFA635 or CFA835 up to date, and finds it again
// after an unplug or sleep. An obs::Client follows OBS Studio over its
// WebSocket server: the display shows the stream and recording, and the
// keypad starts and stops them (ObsPanel). A MediaWatcher follows what
// Windows says is playing (Spotify, a browser...) for the Now Playing page,
// whose keys play, pause and skip (MediaPanel). Left and Right switch pages
// (Pager). The three run on their own threads and post messages to the
// hidden window; everything else runs on this thread.

#include <windows.h>
// After windows.h, which these need.
#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cfa635/charset.h"
#include "cfa635/cjk-font.h"
#include "cfa635/frame.h"
#include "cfa635/screen.h"
#include "chinese-forms.h"
#include "display-worker.h"
#include "graphics-test.h"
#include "media-panel.h"
#include "media/now-playing.h"
#include "obs-panel.h"
#include "obs/client.h"
#include "options.h"
#include "pager.h"
#include "windows/autostart.h"
#include "windows/chinese-forms-setting.h"
#include "windows/display-finder.h"
#include "windows/media-watcher.h"
#include "windows/obs-settings.h"
#include "windows/resource.h"

namespace {

constexpr wchar_t kAppName[] = L"LCD Notifications";
constexpr wchar_t kWindowClass[] = L"LcdNotificationsTray";
// Only one copy runs per user session; a second one exits straight away.
constexpr wchar_t kSingleInstanceMutex[] = L"Local\\LcdNotifications";

constexpr UINT kTrayMessage = WM_APP + 1;
// Posted by the display worker's thread: it has events for TakeEvents().
constexpr UINT kDisplayMessage = WM_APP + 2;
// Posted by the OBS client's thread: its status changed.
constexpr UINT kObsMessage = WM_APP + 3;
// Posted by the media watcher's thread: what's playing changed.
constexpr UINT kMediaMessage = WM_APP + 4;
constexpr UINT kTrayIconId = 1;
constexpr UINT_PTR kQuitTimerId = 1;
// Every second: OBS's timecodes, and prompts that have waited too long.
constexpr UINT_PTR kObsTimerId = 2;
constexpr UINT kObsTimerMs = 1000;
// Four times a second: scrolling text (pages on a CFA835), and the track's
// position.
constexpr UINT_PTR kRenderTimerId = 3;
constexpr UINT kRenderTimerMs = 250;

enum MenuCommand : UINT {
  kMenuVersion = 1,
  kMenuDisplay,
  kMenuObsStatus,
  kMenuMediaStatus,
  kMenuObsSettings,
  kMenuStartAtSignIn,
  kMenuCharsetTest,
  kMenuGraphicsTest,
  // The "Chinese characters" submenu, in ChineseForms' order.
  kMenuChineseAutomatic,
  kMenuChineseHongKong,
  kMenuChineseTaiwan,
  kMenuChineseSimplified,
  kMenuQuit,
};

// The top LED (0) while the app runs: green.
constexpr lcdn::LedColor kRunningLed{.red = 0, .green = 100};

struct TrayApp {
  HINSTANCE instance = nullptr;
  HWND window = nullptr;
  HICON icon = nullptr;
  // Explorer broadcasts this after it restarts; the icon must be added again.
  UINT taskbar_created = 0;
  std::unique_ptr<lcdn::DisplayWorker> display;
  // For the tooltip and the menu: where the display is, or that it isn't.
  std::wstring display_status = L"Looking for the display";
  // The tooltip last shown, so it's only set when it changes.
  std::wstring tooltip;
  std::unique_ptr<lcdn::obs::Client> obs;
  lcdn::ObsPanel obs_panel;
  std::unique_ptr<lcdn::windows::MediaWatcher> media;
  lcdn::MediaPanel media_panel;
  lcdn::Pager pager;
  // The character test (tray menu) shows until then.
  std::chrono::steady_clock::time_point charset_test_until;
  // Chinese and Japanese characters (the app's resource); nullopt if it
  // couldn't be loaded.
  std::optional<lcdn::cfa635::CjkFont> cjk_font;
  // The "Chinese characters" setting, and Windows' region for Automatic.
  lcdn::ChineseForms chinese_forms = lcdn::ChineseForms::kAutomatic;
  std::string country;
  // When the graphics test (tray menu) started, while it runs.
  std::optional<std::chrono::steady_clock::time_point> graphics_test_start;
};

// The font in the app's resources, which stay loaded while it runs.
std::optional<lcdn::cfa635::CjkFont> LoadCjkFont(HINSTANCE instance) {
  HRSRC found =
      FindResourceW(instance, MAKEINTRESOURCEW(LCDN_IDR_CJK_FONT), RT_RCDATA);
  HGLOBAL loaded = found ? LoadResource(instance, found) : nullptr;
  const void* data = loaded ? LockResource(loaded) : nullptr;
  if (data == nullptr) {
    return std::nullopt;
  }
  return lcdn::cfa635::CjkFont::Load(std::span<const uint8_t>(
      static_cast<const uint8_t*>(data), SizeofResource(instance, found)));
}

// How long the character test stays on the display.
constexpr std::chrono::seconds kCharsetTestTime{30};

std::wstring Widen(const std::string& ascii) {
  return {ascii.begin(), ascii.end()};
}

std::wstring FromUtf8(const std::string& utf8) {
  if (utf8.empty()) {
    return {};
  }
  const int size = MultiByteToWideChar(
      CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  std::wstring wide(static_cast<size_t>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                      wide.data(), size);
  return wide;
}

std::optional<lcdn::media::NowPlaying> NowPlaying(const TrayApp& app) {
  return app.media ? app.media->now_playing() : std::nullopt;
}

// The app's icon (resources/icon/app.ico) at the size Windows uses for
// `metric` at the current DPI, or the generic application icon if it's
// missing. The caller destroys it.
HICON LoadAppIcon(HINSTANCE instance, int metric) {
  HICON icon = nullptr;
  if (SUCCEEDED(LoadIconMetric(instance, MAKEINTRESOURCEW(LCDN_IDI_APP), metric,
                               &icon))) {
    return icon;
  }
  return CopyIcon(LoadIconW(nullptr, IDI_APPLICATION));
}

NOTIFYICONDATAW IconData(const TrayApp& app) {
  NOTIFYICONDATAW data{};
  data.cbSize = sizeof(data);
  data.hWnd = app.window;
  data.uID = kTrayIconId;
  return data;
}

std::wstring ObsStatusText(const TrayApp& app) {
  return app.obs ? Widen(lcdn::ObsSummary(app.obs->status())) : L"";
}

std::wstring MediaStatusText(const TrayApp& app) {
  return FromUtf8(lcdn::media::MediaSummary(NowPlaying(app)));
}

// Shell_NotifyIcon cuts it to 127 characters: the long line goes last.
std::wstring TooltipText(const TrayApp& app) {
  return std::wstring(kAppName) + L"\n" + app.display_status + L"\n" +
         ObsStatusText(app) + L"\n" + MediaStatusText(app);
}

bool AddTrayIcon(const TrayApp& app) {
  NOTIFYICONDATAW data = IconData(app);
  data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
  data.uCallbackMessage = kTrayMessage;
  data.hIcon = app.icon;
  wcsncpy_s(data.szTip, TooltipText(app).c_str(), _TRUNCATE);
  if (!Shell_NotifyIconW(NIM_ADD, &data)) {
    return false;
  }
  // Version 4: the callback's lParam holds the event, wParam the position.
  data.uVersion = NOTIFYICON_VERSION_4;
  return Shell_NotifyIconW(NIM_SETVERSION, &data) != FALSE;
}

void UpdateTooltip(TrayApp& app) {
  std::wstring text = TooltipText(app);
  if (text == app.tooltip) {
    return;
  }
  app.tooltip = std::move(text);
  NOTIFYICONDATAW data = IconData(app);
  data.uFlags = NIF_TIP | NIF_SHOWTIP;
  wcsncpy_s(data.szTip, app.tooltip.c_str(), _TRUNCATE);
  Shell_NotifyIconW(NIM_MODIFY, &data);
}

// What the display shows at start, until the first page is rendered.
void ShowRunning(lcdn::DisplayWorker& display) {
  display.SetRow(0, "LCD Notifications");
  display.SetRow(1, "v" LCDN_VERSION);
  display.SetRow(2, "");
  display.SetRow(3, "Ready");
  for (int led = 1; led < lcdn::cfa635::kLedCount; ++led) {
    display.SetLed(led, {.red = 0, .green = 0});
  }
  display.SetLed(0, kRunningLed);
}

// The page the display shows: OBS's only while OBS is turned on.
lcdn::Page CurrentPage(const TrayApp& app) {
  const bool obs_on =
      app.obs && app.obs->status().connection != lcdn::obs::Connection::kOff;
  return obs_on ? app.pager.page() : lcdn::Page::kMedia;
}

// Puts the current page on the display (OBS's LEDs whichever page it is),
// and the state of things in the tooltip.
void Render(TrayApp& app) {
  if (!app.display) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  std::optional<lcdn::ObsFrame> obs_frame;
  if (app.obs) {
    const lcdn::obs::Status status = app.obs->status();
    app.obs_panel.Expire(status, now);
    app.pager.FollowObs(status.stream.active || status.record.active);
    if (status.connection != lcdn::obs::Connection::kOff) {
      obs_frame = RenderObs(status, app.obs_panel.prompt());
    }
  }
  if (app.graphics_test_start &&
      now - *app.graphics_test_start >= lcdn::kGraphicsTestTime) {
    app.graphics_test_start.reset();
  }
  // The pages drawn as pixels on a CFA835; the rest are text.
  std::optional<lcdn::cfa635::Frame> frame;
  if (app.graphics_test_start) {
    if (app.display->graphics() && app.cjk_font) {
      frame = lcdn::GraphicsTestFrame(*app.cjk_font);
    } else {
      const auto rows = lcdn::GraphicsTestUnsupportedRows();
      for (int row = 0; row < lcdn::cfa635::kRows; ++row) {
        app.display->SetRow(row, rows[static_cast<size_t>(row)]);
      }
    }
  } else if (now < app.charset_test_until) {
    const auto rows = lcdn::cfa635::CharsetTestRows();
    for (int row = 0; row < lcdn::cfa635::kRows; ++row) {
      app.display->SetRow(row, rows[static_cast<size_t>(row)]);
    }
  } else if (CurrentPage(app) == lcdn::Page::kObs && obs_frame) {
    for (int row = 0; row < lcdn::cfa635::kRows; ++row) {
      app.display->SetRow(row, obs_frame->rows[static_cast<size_t>(row)]);
    }
  } else {
    // Text on a CFA635; on a CFA835, drawn with the CJK font (or, if it
    // didn't load, the text rows as pixels).
    const std::optional<lcdn::media::NowPlaying> playing = NowPlaying(app);
    const auto rows = app.media_panel.Render(playing, now);
    lcdn::cfa635::Screen screen;
    for (int row = 0; row < lcdn::cfa635::kRows; ++row) {
      const std::string& bytes = rows[static_cast<size_t>(row)];
      app.display->SetDisplayRow(row, bytes);
      screen[static_cast<size_t>(row)] = lcdn::cfa635::FitDisplayRow(bytes);
    }
    frame = app.cjk_font
                ? app.media_panel.Draw(
                      playing, now, *app.cjk_font,
                      lcdn::ChineseRegion(app.chinese_forms, app.country))
                : lcdn::cfa635::FrameFromScreen(screen);
  }
  app.display->SetFrame(std::move(frame));
  for (int led = 1; led < lcdn::cfa635::kLedCount; ++led) {
    app.display->SetLed(led, obs_frame
                                 ? obs_frame->leds[static_cast<size_t>(led - 1)]
                                 : lcdn::LedColor{.red = 0, .green = 0});
  }
  UpdateTooltip(app);
}

// A key from the display: Left and Right switch pages; the rest are the
// page's.
void HandleKey(TrayApp& app, const lcdn::cfa635::KeyEvent& key) {
  const bool obs_on =
      app.obs && app.obs->status().connection != lcdn::obs::Connection::kOff;
  if (obs_on && app.pager.OnKey(key)) {
    app.obs_panel.Cancel();
    return;
  }
  if (CurrentPage(app) == lcdn::Page::kObs) {
    if (const std::optional<std::string_view> request = app.obs_panel.OnKey(
            key, app.obs->status(), std::chrono::steady_clock::now())) {
      app.obs->Request(*request);
    }
  } else if (app.media) {
    if (const std::optional<lcdn::media::Command> command =
            lcdn::MediaPanel::OnKey(key, NowPlaying(app))) {
      app.media->Send(*command);
    }
  }
}

// Reads the display worker's events: connections change the status shown in
// the tooltip and menu; key presses go to HandleKey().
void HandleDisplayEvents(TrayApp& app) {
  if (!app.display) {
    return;
  }
  for (const lcdn::DisplayEvent& event : app.display->TakeEvents()) {
    switch (event.type) {
      case lcdn::DisplayEvent::Type::kConnected:
        app.display_status = L"Display on " + Widen(event.detail);
        break;
      case lcdn::DisplayEvent::Type::kDisconnected:
        app.display_status = L"Looking for the display";
        break;
      case lcdn::DisplayEvent::Type::kKey:
        HandleKey(app, event.key);
        break;
    }
  }
  Render(app);
}

// What it's left showing after the app quits.
void ShowStopped(lcdn::DisplayWorker& display) {
  display.SetRow(0, "LCD Notifications");
  display.SetRow(1, "");
  display.SetRow(2, "");
  display.SetRow(3, "Not running");
  display.SetFrame(std::nullopt);
  for (int led = 0; led < lcdn::cfa635::kLedCount; ++led) {
    display.SetLed(led, {.red = 0, .green = 0});
  }
}

void RemoveTrayIcon(const TrayApp& app) {
  NOTIFYICONDATAW data = IconData(app);
  Shell_NotifyIconW(NIM_DELETE, &data);
}

// How the "Chinese characters" menu names a region's forms.
const wchar_t* RegionName(lcdn::cfa635::Region region) {
  switch (region) {
    case lcdn::cfa635::Region::kTaiwan:
      return L"Taiwan";
    case lcdn::cfa635::Region::kChina:
      return L"Simplified";
    case lcdn::cfa635::Region::kJapan:
      return L"Japanese";
    case lcdn::cfa635::Region::kHongKong:
      break;
  }
  return L"Hong Kong";
}

// The "Chinese characters" submenu: one of its items is checked.
HMENU ChineseMenu(const TrayApp& app) {
  HMENU menu = CreatePopupMenu();
  if (menu == nullptr) {
    return nullptr;
  }
  const std::wstring automatic =
      std::wstring(L"Automatic (") +
      RegionName(lcdn::RegionForCountry(app.country)) + L")";
  AppendMenuW(menu, MF_STRING, kMenuChineseAutomatic, automatic.c_str());
  AppendMenuW(menu, MF_STRING, kMenuChineseHongKong, L"Hong Kong");
  AppendMenuW(menu, MF_STRING, kMenuChineseTaiwan, L"Taiwan");
  AppendMenuW(menu, MF_STRING, kMenuChineseSimplified, L"Simplified");
  CheckMenuRadioItem(
      menu, kMenuChineseAutomatic, kMenuChineseSimplified,
      kMenuChineseAutomatic + static_cast<UINT>(app.chinese_forms),
      MF_BYCOMMAND);
  return menu;
}

void ShowMenu(const TrayApp& app, int x, int y) {
  HMENU menu = CreatePopupMenu();
  if (menu == nullptr) {
    return;
  }
  AppendMenuW(menu, MF_STRING | MF_GRAYED, kMenuVersion,
              L"LCD Notifications " LCDN_VERSION_W);
  AppendMenuW(menu, MF_STRING | MF_GRAYED, kMenuDisplay,
              app.display_status.c_str());
  const std::wstring obs_status = ObsStatusText(app);
  AppendMenuW(menu, MF_STRING | MF_GRAYED, kMenuObsStatus, obs_status.c_str());
  const std::wstring media_status = MediaStatusText(app);
  AppendMenuW(menu, MF_STRING | MF_GRAYED, kMenuMediaStatus,
              media_status.c_str());
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kMenuObsSettings, L"OBS connection...");
  AppendMenuW(
      menu,
      MF_STRING | (lcdn::windows::StartsAtSignIn() ? MF_CHECKED : MF_UNCHECKED),
      kMenuStartAtSignIn, L"Start at sign-in");
  if (HMENU chinese = ChineseMenu(app)) {
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(chinese),
                L"Chinese characters");
  }
  AppendMenuW(menu, MF_STRING, kMenuCharsetTest, L"Character test");
  AppendMenuW(menu, MF_STRING, kMenuGraphicsTest, L"Graphics test");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kMenuQuit, L"Quit");
  // Without this the menu doesn't close when the user clicks elsewhere.
  SetForegroundWindow(app.window);
  TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, x, y, app.window, nullptr);
  DestroyMenu(menu);
}

// Stops OBS and the display (leaving "Not running" on it) and removes the
// tray icon. Safe to call more than once.
void ShutDown(TrayApp& app) {
  KillTimer(app.window, kObsTimerId);
  KillTimer(app.window, kRenderTimerId);
  if (app.media) {
    app.media->Stop();
    app.media.reset();
  }
  if (app.obs) {
    app.obs->Stop();
    app.obs.reset();
  }
  if (app.display) {
    // Stop() sends the goodbye, then closes the port.
    ShowStopped(*app.display);
    app.display->Stop();
    app.display.reset();
  }
  RemoveTrayIcon(app);
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                            LPARAM lparam) {
  auto* app =
      reinterpret_cast<TrayApp*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
    app = static_cast<TrayApp*>(create->lpCreateParams);
    app->window = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
  }
  if (app == nullptr) {
    return DefWindowProcW(window, message, wparam, lparam);
  }
  if (app->taskbar_created != 0 && message == app->taskbar_created) {
    AddTrayIcon(*app);
    return 0;
  }
  switch (message) {
    case kTrayMessage:
      if (LOWORD(lparam) == WM_CONTEXTMENU || LOWORD(lparam) == NIN_SELECT ||
          LOWORD(lparam) == NIN_KEYSELECT) {
        ShowMenu(*app, GET_X_LPARAM(wparam), GET_Y_LPARAM(wparam));
      }
      return 0;
    case WM_COMMAND:
      if (LOWORD(wparam) == kMenuQuit) {
        DestroyWindow(window);
      } else if (LOWORD(wparam) == kMenuCharsetTest) {
        app->graphics_test_start.reset();
        app->charset_test_until =
            std::chrono::steady_clock::now() + kCharsetTestTime;
        Render(*app);
      } else if (LOWORD(wparam) == kMenuGraphicsTest) {
        app->charset_test_until = {};
        app->graphics_test_start = std::chrono::steady_clock::now();
        Render(*app);
      } else if (LOWORD(wparam) >= kMenuChineseAutomatic &&
                 LOWORD(wparam) <= kMenuChineseSimplified) {
        app->chinese_forms = static_cast<lcdn::ChineseForms>(
            LOWORD(wparam) - kMenuChineseAutomatic);
        if (!lcdn::windows::SaveChineseForms(app->chinese_forms)) {
          MessageBoxW(window, L"The setting couldn't be saved.", kAppName,
                      MB_OK | MB_ICONWARNING);
        }
        Render(*app);
      } else if (LOWORD(wparam) == kMenuStartAtSignIn) {
        if (!lcdn::windows::SetStartAtSignIn(
                !lcdn::windows::StartsAtSignIn())) {
          MessageBoxW(window, L"The setting couldn't be saved.", kAppName,
                      MB_OK | MB_ICONWARNING);
        }
      } else if (LOWORD(wparam) == kMenuObsSettings && app->obs &&
                 lcdn::windows::EditObsSettings(app->instance, window)) {
        app->obs->Start(lcdn::windows::LoadObsSettings());
      }
      return 0;
    case WM_SETTINGCHANGE:
      // Perhaps Windows' region, for Automatic.
      app->country = lcdn::windows::WindowsCountry();
      Render(*app);
      return 0;
    case kDisplayMessage:
      HandleDisplayEvents(*app);
      return 0;
    case kObsMessage:
    case kMediaMessage:
      Render(*app);
      return 0;
    case WM_TIMER:
      if (wparam == kQuitTimerId) {
        DestroyWindow(window);
      } else if (wparam == kObsTimerId && app->obs) {
        const lcdn::obs::Status status = app->obs->status();
        if (status.stream.active || status.record.active) {
          app->obs->PollStatus();
        }
      } else if (wparam == kRenderTimerId) {
        Render(*app);
      }
      return 0;
    // Windows is signing out or shutting down, or the installer's Restart
    // Manager wants the app closed: the process may end as soon as
    // WM_ENDSESSION returns, so say goodbye now. (The installer itself sends
    // WM_CLOSE, which ends in WM_DESTROY.)
    case WM_QUERYENDSESSION:
      return TRUE;
    case WM_ENDSESSION:
      if (wparam != FALSE) {
        ShutDown(*app);
      }
      return 0;
    case WM_DESTROY:
      ShutDown(*app);
      PostQuitMessage(0);
      return 0;
    default:
      return DefWindowProcW(window, message, wparam, lparam);
  }
}

// Writes the version to stdout. The app is a GUI program, so it has a
// console only if the one that started it is attached.
int PrintVersion() {
  HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
  if (out == nullptr || out == INVALID_HANDLE_VALUE) {
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
      return 1;
    }
    out = GetStdHandle(STD_OUTPUT_HANDLE);
  }
  constexpr char kVersionLine[] = "lcd-notifications " LCDN_VERSION "\n";
  DWORD written = 0;
  return WriteFile(out, kVersionLine, sizeof(kVersionLine) - 1, &written,
                   nullptr)
             ? 0
             : 1;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE /*previous*/,
                    PWSTR command_line, int /*show*/) {
  if (command_line != nullptr && std::wcscmp(command_line, L"--version") == 0) {
    return PrintVersion();
  }

  HANDLE mutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutex);
  if (mutex != nullptr && GetLastError() == ERROR_ALREADY_EXISTS) {
    CloseHandle(mutex);
    return 0;
  }

  TrayApp app;
  app.instance = instance;
  app.cjk_font = LoadCjkFont(instance);
  app.chinese_forms = lcdn::windows::LoadChineseForms();
  app.country = lcdn::windows::WindowsCountry();
  // The small size is the notification area's.
  app.icon = LoadAppIcon(instance, LIM_SMALL);
  HICON large_icon = LoadAppIcon(instance, LIM_LARGE);
  app.taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");

  WNDCLASSEXW window_class{};
  window_class.cbSize = sizeof(window_class);
  window_class.lpfnWndProc = WindowProc;
  window_class.hInstance = instance;
  window_class.hIcon = large_icon;
  window_class.hIconSm = app.icon;
  window_class.lpszClassName = kWindowClass;
  if (RegisterClassExW(&window_class) == 0) {
    return 1;
  }
  // A hidden top-level window rather than a message-only one: message-only
  // windows don't receive the TaskbarCreated broadcast.
  if (CreateWindowExW(0, kWindowClass, kAppName, 0, 0, 0, 0, 0, nullptr,
                      nullptr, instance, &app) == nullptr) {
    return 1;
  }
  if (!AddTrayIcon(app)) {
    // No notification area yet (Explorer still starting, or a CI runner's
    // session): keep running, TaskbarCreated adds the icon later.
    OutputDebugStringW(L"LCD Notifications: couldn't add the tray icon\n");
  }

  // Started after the window exists: its events are posted to it.
  HWND window = app.window;
  app.display = std::make_unique<lcdn::DisplayWorker>(
      lcdn::windows::OpenDisplay,
      [window] { PostMessageW(window, kDisplayMessage, 0, 0); });
  ShowRunning(*app.display);
  app.display->Start();

  app.obs = std::make_unique<lcdn::obs::Client>(
      [window] { PostMessageW(window, kObsMessage, 0, 0); });
  app.obs->Start(lcdn::windows::LoadObsSettings());
  SetTimer(app.window, kObsTimerId, kObsTimerMs, nullptr);

  app.media = std::make_unique<lcdn::windows::MediaWatcher>(
      [window] { PostMessageW(window, kMediaMessage, 0, 0); });
  app.media->Start();
  SetTimer(app.window, kRenderTimerId, kRenderTimerMs, nullptr);

  const UINT quit_after_ms =
      lcdn::ParseQuitAfterMs(std::getenv(lcdn::kQuitAfterMsEnv));
  if (quit_after_ms != 0) {
    SetTimer(app.window, kQuitTimerId, quit_after_ms, nullptr);
  }

  MSG message;
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
  DestroyIcon(app.icon);
  DestroyIcon(large_icon);
  if (mutex != nullptr) {
    CloseHandle(mutex);
  }
  return static_cast<int>(message.wParam);
}
