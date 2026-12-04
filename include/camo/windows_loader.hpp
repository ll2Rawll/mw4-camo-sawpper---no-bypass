#pragma once
#include "camo/windows_support.hpp"
#include <cstdint>

namespace camo::win {
struct LoadResult {
    DWORD error = 0;
    DWORD component_status = 0;
    bool loaded = false;
    std::wstring message;
};
// Conventional Windows LoadLibraryW loading. The caller owns the process handle
// and must validate its target first. No privilege escalation or bypass.
LoadResult load_component(HANDLE process, DWORD pid, const std::wstring& dll,
                          const char* entry, DWORD timeout_ms = 30000);
// Production entry point: only the exact reported Steam executable is accepted.
LoadResult open_player_controls(DWORD pid, const std::wstring& dll);
}
