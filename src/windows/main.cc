// The Windows app: a notification-area (tray) icon with a menu. It owns no
// visible window; a hidden one receives the icon's messages.
//
// A DisplayWorker keeps the CFA635 or CFA835 showing the app's name and
// status, and finds the display again after an unplug or sleep. Next: custom
// messages, then the OBS WebSocket client.

#include <windows.h>
// After windows.h, which these need.
#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>

#include <cstdlib>
#include <cwchar>
#include <memory>
#include <string>

#include "display-worker.h"
#include "options.h"
#include "windows/display-finder.h"
#include "windows/resource.h"

namespace {

constexpr wchar_t kAppName[] = L"LCD Notifications";
constexpr wchar_t kWindowClass[] = L"LcdNotificationsTray";
// Only one copy runs per user session; a second one exits straight away.
constexpr wchar_t kSingleInstanceMutex[] = L"Local\\LcdNotifications";

constexpr UINT kTrayMessage = WM_APP + 1;
// Posted by the display worker's thread: it has events for TakeEvents().
constexpr UINT kDisplayMessage = WM_APP + 2;
constexpr UINT kTrayIconId = 1;
constexpr UINT_PTR kQuitTimerId = 1;

enum MenuCommand : UINT { kMenuVersion = 1, kMenuDisplay, kMenuQuit };

// The top LED (0) while the app runs: green.
constexpr lcdn::LedColor kRunningLed{.red = 0, .green = 100};

struct TrayApp {
  HWND window = nullptr;
  HICON icon = nullptr;
  // Explorer broadcasts this after it restarts; the icon must be added again.
  UINT taskbar_created = 0;
  std::unique_ptr<lcdn::DisplayWorker> display;
  // For the tooltip and the menu: where the display is, or that it isn't.
  std::wstring display_status = L"Looking for the display";
};

std::wstring Widen(const std::string& ascii) {
  return {ascii.begin(), ascii.end()};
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

bool AddTrayIcon(const TrayApp& app) {
  NOTIFYICONDATAW data = IconData(app);
  data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
  data.uCallbackMessage = kTrayMessage;
  data.hIcon = app.icon;
  const std::wstring tip = std::wstring(kAppName) + L"\n" + app.display_status;
  wcsncpy_s(data.szTip, tip.c_str(), _TRUNCATE);
  if (!Shell_NotifyIconW(NIM_ADD, &data)) {
    return false;
  }
  // Version 4: the callback's lParam holds the event, wParam the position.
  data.uVersion = NOTIFYICON_VERSION_4;
  return Shell_NotifyIconW(NIM_SETVERSION, &data) != FALSE;
}

void UpdateTooltip(const TrayApp& app) {
  NOTIFYICONDATAW data = IconData(app);
  data.uFlags = NIF_TIP | NIF_SHOWTIP;
  const std::wstring tip = std::wstring(kAppName) + L"\n" + app.display_status;
  wcsncpy_s(data.szTip, tip.c_str(), _TRUNCATE);
  Shell_NotifyIconW(NIM_MODIFY, &data);
}

// Reads the display worker's events: connections change the status shown in
// the tooltip and menu. Key presses aren't used yet.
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
        break;
    }
  }
  UpdateTooltip(app);
}

// What the display shows while the app runs.
void ShowRunning(lcdn::DisplayWorker& display) {
  display.SetRow(0, "LCD Notifications");
  display.SetRow(1, "v" LCDN_VERSION);
  display.SetRow(2, "");
  display.SetRow(3, "Ready");
  display.SetLed(0, kRunningLed);
}

// What it's left showing after the app quits.
void ShowStopped(lcdn::DisplayWorker& display) {
  display.SetRow(0, "LCD Notifications");
  display.SetRow(1, "");
  display.SetRow(2, "");
  display.SetRow(3, "Not running");
  display.SetLed(0, {.red = 0, .green = 0});
}

void RemoveTrayIcon(const TrayApp& app) {
  NOTIFYICONDATAW data = IconData(app);
  Shell_NotifyIconW(NIM_DELETE, &data);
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
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, kMenuQuit, L"Quit");
  // Without this the menu doesn't close when the user clicks elsewhere.
  SetForegroundWindow(app.window);
  TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, x, y, app.window, nullptr);
  DestroyMenu(menu);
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
      }
      return 0;
    case kDisplayMessage:
      HandleDisplayEvents(*app);
      return 0;
    case WM_TIMER:
      if (wparam == kQuitTimerId) {
        DestroyWindow(window);
      }
      return 0;
    case WM_DESTROY:
      if (app->display) {
        // Stop() sends the goodbye, then closes the port.
        ShowStopped(*app->display);
        app->display->Stop();
      }
      RemoveTrayIcon(*app);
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
