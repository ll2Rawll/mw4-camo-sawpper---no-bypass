#include "camo/windows_loader.hpp"
#include "camo/player_panel.hpp"
#include <tlhelp32.h>
#include <memory>
#include <string_view>
#include <thread>

namespace {
using namespace camo::win;
constexpr int process_list = 201, refresh_button = 202, open_button = 203, status_label = 204, preview_button = 205;
constexpr UINT loaded_message = WM_APP + 1;
bool busy = false;
bool startup_timed_out = false;
std::uint32_t preview_id = 0, preview_status = 7;
std::uint64_t preview_batches = 0;
bool demo_select(std::uint32_t id) {
    if (id < 1 || id > 5) { preview_id = 0; preview_status = 9; return true; }
    preview_id = id; preview_status = 0; ++preview_batches; return true;
}
bool demo_next() { return demo_select(preview_id >= 5 ? 1 : preview_id + 1); }
void demo_disable() { preview_id = 0; preview_status = 7; }
std::uint32_t demo_status() { return preview_status; }
std::uint32_t demo_selected() { return preview_id; }
std::uint32_t demo_loaded() { return 6; }
std::uint32_t demo_pending() { return 0; }
std::uint64_t demo_applied() { return preview_batches; }
HWND preview(HINSTANCE instance) {
    return create_player_panel(instance, {demo_select, demo_next, demo_disable, demo_status,
        demo_selected, demo_loaded, demo_pending, demo_applied}, true);
}
void refresh_processes(HWND window) {
    const auto combo = GetDlgItem(window, process_list);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    PROCESSENTRY32W item{};
    item.dwSize = sizeof(item);
    if (snapshot.value != INVALID_HANDLE_VALUE && Process32FirstW(snapshot.value, &item)) do {
        if (_wcsicmp(item.szExeFile, L"cod.exe") != 0) continue;
        const auto label = L"cod.exe — PID " + std::to_wstring(item.th32ProcessID);
        const auto index = SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (index >= 0) SendMessageW(combo, CB_SETITEMDATA, static_cast<WPARAM>(index), item.th32ProcessID);
    } while (Process32NextW(snapshot.value, &item));
    const bool found = SendMessageW(combo, CB_GETCOUNT, 0, 0) > 0;
    if (found) SendMessageW(combo, CB_SETCURSEL, 0, 0);
    EnableWindow(GetDlgItem(window, open_button), found && !startup_timed_out);
    SetDlgItemTextW(window, status_label, found ? L"Select the game process, then open the controls. Its build will be checked first." :
        L"No cod.exe process found. Start the Steam game, then select Refresh.");
}
void set_busy(HWND window, bool value) {
    busy = value;
    for (int id : {process_list, refresh_button, open_button, preview_button}) EnableWindow(GetDlgItem(window, id), !value);
    if (startup_timed_out) EnableWindow(GetDlgItem(window, open_button), FALSE);
}
LRESULT handle_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE:
        control(window, L"STATIC", L"MW4 CAMO — ll2Rawll", 0, 0, 22, 20, 440, 24);
        control(window, L"STATIC", L"Open a separate camo-control window for the supported Steam build.", 0, 0, 22, 56, 440, 40);
        control(window, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, process_list, 22, 106, 310, 180);
        control(window, L"BUTTON", L"&Refresh", WS_TABSTOP, refresh_button, 344, 104, 96, 30);
        control(window, L"BUTTON", L"&Open camo controls", WS_TABSTOP | BS_DEFPUSHBUTTON, open_button, 22, 156, 244, 38);
        control(window, L"BUTTON", L"&Preview interface", WS_TABSTOP, preview_button, 280, 156, 160, 38);
        control(window, L"STATIC", L"", 0, status_label, 22, 218, 418, 94);
        control(window, L"STATIC", L"Experimental • Steam build A142B0C7\nKeep camo_runtime.dll beside this launcher. Alt+Tab to use the controls.", 0, 0, 22, 338, 418, 44);
        for (int id : {process_list, refresh_button, open_button, preview_button, status_label})
            if (!GetDlgItem(window, id)) return -1;
        refresh_processes(window);
        return 0;
    case WM_COMMAND:
        if (busy) return 0;
        if (LOWORD(wparam) == refresh_button) { refresh_processes(window); return 0; }
        if (LOWORD(wparam) == preview_button) {
            // A separate process gives the preview its own message loop. No game
            // process is opened and no runtime DLL is loaded by this mode.
            const auto exe = module_path();
            std::wstring command = L"\"" + exe + L"\" --preview";
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION child{};
            if (CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &child)) {
                CloseHandle(child.hThread); CloseHandle(child.hProcess);
            } else SetDlgItemTextW(window, status_label, L"The interface preview could not start.");
            return 0;
        }
        if (LOWORD(wparam) == open_button) {
            if (startup_timed_out) return 0;
            const auto combo = GetDlgItem(window, process_list);
            const auto selected = SendMessageW(combo, CB_GETCURSEL, 0, 0);
            if (selected == CB_ERR) return 0;
            const auto pid = static_cast<DWORD>(SendMessageW(combo, CB_GETITEMDATA, static_cast<WPARAM>(selected), 0));
            const auto exe = module_path();
            const auto dll = exe.substr(0, exe.find_last_of(L"/\\") + 1) + L"camo_runtime.dll";
            set_busy(window, true);
            SetDlgItemTextW(window, status_label, L"Checking the executable and opening the controls. Please wait…");
            try {
                std::thread([window, pid, dll] {
                    auto result = std::make_unique<LoadResult>();
                    try { *result = open_player_controls(pid, dll); }
                    catch (...) { result->error = ERROR_NOT_ENOUGH_MEMORY; result->message = L"Startup could not complete."; }
                    if (PostMessageW(window, loaded_message, 0, reinterpret_cast<LPARAM>(result.get()))) result.release();
                }).detach();
            } catch (...) { set_busy(window, false); SetDlgItemTextW(window, status_label, L"The startup worker could not be created."); }
            return 0;
        }
        break;
    case loaded_message: {
        std::unique_ptr<LoadResult> result(reinterpret_cast<LoadResult*>(lparam));
        set_busy(window, false);
        if (result->error) SetDlgItemTextW(window, status_label, result->message.c_str());
        else if (result->component_status) SetDlgItemTextW(window, status_label, runtime_status_text(result->component_status));
        else SetDlgItemTextW(window, status_label, L"Controls opened. Use Alt+Tab if they are behind the game. Choose Next loaded or enter an ID, then wait for a weapon rebuild.");
        // A timed-out Windows thread may still finish later. Avoid stacking
        // another startup while its completion is unknown.
        if (result->error == ERROR_TIMEOUT) {
            startup_timed_out = true;
            EnableWindow(GetDlgItem(window, open_button), FALSE);
        }
        return 0;
    }
    case WM_CLOSE:
        if (busy) { SetDlgItemTextW(window, status_label, L"Startup is still running. Wait for its result before closing."); return 0; }
        DestroyWindow(window); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    try { return handle_message(window, message, wparam, lparam); }
    catch (...) {
        if (message == WM_CREATE) return -1;
        SetDlgItemTextW(window, status_label, L"The launcher could not complete that operation.");
        return DefWindowProcW(window, message, wparam, lparam);
    }
}
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR command_line, int show) {
    try {
        HWND window = nullptr;
        if (std::string_view(command_line) == "--preview") window = preview(instance);
        else {
            WNDCLASSW cls{};
            cls.lpfnWndProc = procedure; cls.hInstance = instance;
            cls.lpszClassName = L"ll2Rawll.Camo.Launcher.v2";
            cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
            if (!RegisterClassW(&cls)) return 1;
            constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
            RECT rect{0, 0, 464, 408}; AdjustWindowRect(&rect, style, FALSE);
            window = CreateWindowExW(0, cls.lpszClassName, L"MW4 Camo Launcher — ll2Rawll", style,
                CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
                nullptr, nullptr, instance, nullptr);
        }
        if (!window) return 1;
        ShowWindow(window, show); UpdateWindow(window);
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            if (!IsDialogMessageW(window, &message)) { TranslateMessage(&message); DispatchMessageW(&message); }
        }
        return 0;
    } catch (...) { MessageBoxW(nullptr, L"The launcher could not start.", L"MW4 Camo", MB_OK | MB_ICONERROR); return 1; }
}
