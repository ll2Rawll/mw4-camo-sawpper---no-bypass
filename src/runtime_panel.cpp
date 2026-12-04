#include "camo/runtime_api.hpp"
#include "camo/player_panel.hpp"
#include <atomic>

namespace {
SRWLOCK launch_lock = SRWLOCK_INIT;
std::atomic<HWND> panel_window{nullptr};
std::atomic<bool> running{false};
std::atomic<DWORD> launch_status{12};
HANDLE opened = nullptr;
HMODULE runtime_module = nullptr;
DWORD WINAPI panel_thread(void*) {
    HWND window = nullptr;
    try {
        window = camo::win::create_player_panel(runtime_module, {CamoSelectId, CamoSelectNext, CamoDisable,
            CamoGetStatus, CamoGetSelectedId, CamoGetLoadedCount, CamoGetPendingAction, CamoGetAppliedRebuildCount});
        panel_window.store(window);
        if (window) { ShowWindow(window, SW_SHOW); UpdateWindow(window); }
    } catch (...) { window = nullptr; }
    launch_status.store(window ? 0 : 12);
    SetEvent(opened);
    if (window) {
        MSG message{};
        while (IsWindow(window) && GetMessageW(&message, nullptr, 0, 0) > 0) {
            if (!IsDialogMessageW(window, &message)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
    }
    panel_window.store(nullptr);
    running.store(false);
    return 0;
}
}
CAMO_API std::uint32_t __stdcall CamoOpenPlayerInterface(void*) {
    AcquireSRWLockExclusive(&launch_lock);
    struct Unlock { ~Unlock() { ReleaseSRWLockExclusive(&launch_lock); } } unlock;
    if (running.load()) {
        const auto window = panel_window.load();
        if (window) { ShowWindowAsync(window, SW_RESTORE); SetForegroundWindow(window); return 0; }
        return 13;
    }
    const auto result = CamoInitialize();
    if (result != 0) return result;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&launch_lock), &runtime_module)) return 12;
    if (!opened) opened = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!opened || !ResetEvent(opened)) return 12;
    running.store(true);
    HANDLE thread = CreateThread(nullptr, 0, panel_thread, nullptr, 0, nullptr);
    if (!thread) { running.store(false); return 12; }
    CloseHandle(thread);
    return WaitForSingleObject(opened, 10000) == WAIT_OBJECT_0 ? launch_status.load() : 13;
}
