#pragma once
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0A00
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <string>
#include <string_view>

namespace camo::win {
inline constexpr char steam_sha256[] = "a142b0c7f3caf01f845e0c011dbf14f8224b612602f513966ae39278b909ad77";
class Handle {
public:
    HANDLE value;
    explicit Handle(HANDLE handle = nullptr) : value(handle) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
std::wstring module_path(HMODULE module = nullptr);
std::wstring process_path(HANDLE process);
std::wstring error_text(DWORD code);
// Returns false on a read/hash error; a successful hash may still be a mismatch.
bool file_hash_matches(const std::wstring& path, std::string_view expected, bool& matches);
HWND control(HWND parent, const wchar_t* kind, const wchar_t* text, DWORD style,
             int id, int x, int y, int width, int height);
}
