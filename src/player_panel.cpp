#include "camo/player_panel.hpp"
#include "camo/windows_support.hpp"
#include <array>
#include <memory>
#include <string>

namespace camo::win {
const wchar_t* runtime_status_text(std::uint32_t value) {
    switch (value) {
    case 0: return L"Selection applied during a weapon rebuild.";
    case 1: return L"The runtime has not initialized.";
    case 2: return L"This game executable is not the supported Steam build.";
    case 3: return L"Could not read or hash the game executable.";
    case 4: return L"Initialization could not access the required data.";
    case 5: return L"The game code does not match this build's expected instructions.";
    case 6: return L"The runtime hook could not start or stop.";
    case 7: return L"Overrides are disabled. Choose a camo or select Next loaded.";
    case 8: return L"The camo catalog is unavailable. Wait for the map to load, then try again.";
    case 9: return L"That camo is unavailable or is a default entry. Try Next loaded.";
    case 10: return L"The weapon data could not be used. No override was written for that rebuild.";
    case 11: return L"The runtime has stopped for this session. Restart the game to use it again.";
    case 12: return L"The control window could not be created.";
    case 13: return L"The control window is still opening. Wait before trying again.";
    default: return L"The runtime returned an unknown status.";
    }
}
namespace {
constexpr wchar_t class_name[] = L"ll2Rawll.Camo.PlayerPanel.v2";
struct Panel {
    PanelApi api;
    bool preview;
    bool input_error = false;
};
struct Creation { Panel* panel; bool claimed = false; };
void refresh(HWND window, Panel& panel) {
    const auto& api = panel.api;
    const auto pending = api.pending();
    if (!panel.input_error) {
        const wchar_t* text = pending == 3 ? L"Disable requested. Waiting for a weapon rebuild." :
            pending ? L"Selection queued. Waiting for a weapon rebuild." : runtime_status_text(api.status());
        SetDlgItemTextW(window, PanelControl::status, text);
    }
    const std::wstring details = L"Selected ID: " + (api.selected() ? std::to_wstring(api.selected()) : L"None") +
        L"     Catalog slots: " + (api.loaded() ? std::to_wstring(api.loaded()) : L"Not loaded") +
        L"\nApplied rebuilds: " + std::to_wstring(api.applied());
    SetDlgItemTextW(window, PanelControl::detail, details.c_str());
    const auto status = api.status();
    const bool enabled = status == 0 || (status >= 7 && status <= 10);
    for (int id : {PanelControl::apply, PanelControl::next, PanelControl::disable})
        EnableWindow(GetDlgItem(window, id), enabled);
}
LRESULT handle_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* panel = reinterpret_cast<Panel*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* creation = static_cast<Creation*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        creation->claimed = true;
        panel = creation->panel;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(panel));
    }
    if (!panel) return DefWindowProcW(window, message, wparam, lparam);
    switch (message) {
    case WM_CREATE:
        control(window, L"STATIC", panel->preview ? L"CONTROL PREVIEW — no game connection" : L"MW4 CAMO CONTROLS", 0, 0, 22, 20, 440, 22);
        control(window, L"STATIC", L"Choose an ID, or cycle through loaded camos.", 0, 0, 22, 50, 440, 22);
        control(window, L"STATIC", L"Camo ID (1–8190)", 0, 0, 22, 90, 180, 20);
        control(window, L"EDIT", L"1", WS_BORDER | WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL, PanelControl::camo_id, 22, 116, 180, 28);
        SendDlgItemMessageW(window, PanelControl::camo_id, EM_SETLIMITTEXT, 4, 0);
        control(window, L"BUTTON", L"&Apply ID", WS_TABSTOP | BS_DEFPUSHBUTTON, PanelControl::apply, 216, 115, 116, 30);
        control(window, L"BUTTON", L"&Next loaded", WS_TABSTOP, PanelControl::next, 22, 164, 180, 34);
        control(window, L"BUTTON", L"&Disable overrides", WS_TABSTOP, PanelControl::disable, 216, 164, 226, 34);
        control(window, L"STATIC", L"", 0, PanelControl::status, 22, 222, 420, 54);
        control(window, L"STATIC", L"", 0, PanelControl::detail, 22, 282, 420, 42);
        control(window, L"STATIC", L"Changes wait for a weapon rebuild; there is no instant refresh.\nClosing this window keeps your selection. Reopen it from the launcher.", 0, 0, 22, 342, 420, 50);
        for (int id : {camo_id, apply, next, disable, status, detail})
            if (!GetDlgItem(window, id)) return -1;
        SetTimer(window, 1, 250, nullptr);
        refresh(window, *panel);
        return 0;
    case WM_TIMER:
        refresh(window, *panel);
        return 0;
    case WM_COMMAND: {
        const auto id = LOWORD(wparam);
        if (id == camo_id && HIWORD(wparam) == EN_CHANGE) { panel->input_error = false; return 0; }
        if (id != apply && id != next && id != disable) break;
        panel->input_error = false;
        bool accepted = true;
        if (id == apply) {
            std::array<wchar_t, 16> text{};
            GetDlgItemTextW(window, camo_id, text.data(), static_cast<int>(text.size()));
            std::uint32_t value = 0;
            bool valid = text[0] != 0;
            for (const auto c : text) {
                if (c == 0) break;
                if (c < L'0' || c > L'9' || value > 8190) { valid = false; break; }
                value = value * 10 + static_cast<std::uint32_t>(c - L'0');
            }
            if (!valid || value == 0 || value > 8190) {
                panel->input_error = true;
                SetDlgItemTextW(window, status, L"Enter a camo ID from 1 to 8190.");
                return 0;
            }
            accepted = panel->api.select_id(value);
        } else if (id == next) accepted = panel->api.next();
        else panel->api.disable();
        if (!accepted) {
            panel->input_error = true;
            SetDlgItemTextW(window, status, L"The runtime did not accept the request. Check its status or reopen the controls.");
        } else refresh(window, *panel);
        return 0;
    }
    case WM_DESTROY: KillTimer(window, 1); PostQuitMessage(0); return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        delete panel;
        return DefWindowProcW(window, message, wparam, lparam);
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    try { return handle_message(window, message, wparam, lparam); }
    catch (...) {
        if (message == WM_NCCREATE) return FALSE;
        if (message == WM_CREATE) return -1;
        SetDlgItemTextW(window, status, L"The controls could not complete that operation.");
        return DefWindowProcW(window, message, wparam, lparam);
    }
}
}
HWND create_player_panel(HINSTANCE instance, PanelApi api, bool preview) {
    WNDCLASSW cls{};
    cls.lpfnWndProc = procedure;
    cls.hInstance = instance;
    cls.lpszClassName = class_name;
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return nullptr;
    auto panel = std::make_unique<Panel>(Panel{api, preview, false});
    constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect{0, 0, 464, 414};
    AdjustWindowRect(&rect, style, FALSE);
    // WM_NCDESTROY owns the state after successful WM_NCCREATE, including a
    // later WM_CREATE failure. Do not free it twice when CreateWindow fails.
    Creation creation{panel.get(), false};
    HWND window = CreateWindowExW(0, class_name, L"MW4 Camo Controls — ll2Rawll", style,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, instance, &creation);
    if (creation.claimed) panel.release();
    return window;
}
}
