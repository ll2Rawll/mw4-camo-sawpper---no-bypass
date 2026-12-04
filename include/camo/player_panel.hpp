#pragma once
#include <windows.h>
#include <cstdint>

namespace camo::win {
// Small view/backend boundary so UI behavior can be tested without the game.
struct PanelApi {
    bool (*select_id)(std::uint32_t);
    bool (*next)();
    void (*disable)();
    std::uint32_t (*status)();
    std::uint32_t (*selected)();
    std::uint32_t (*loaded)();
    std::uint32_t (*pending)();
    std::uint64_t (*applied)();
};
enum PanelControl : int { camo_id = 101, apply = 102, next = 103, disable = 104, status = 105, detail = 106 };
HWND create_player_panel(HINSTANCE instance, PanelApi api, bool preview = false);
const wchar_t* runtime_status_text(std::uint32_t status);
}
