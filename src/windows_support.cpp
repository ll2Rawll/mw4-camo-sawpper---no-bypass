#include "camo/windows_support.hpp"
#include <bcrypt.h>
#include <array>
#include <vector>

namespace camo::win {
std::wstring module_path(HMODULE module) {
    std::array<wchar_t, 32768> path{};
    const DWORD size = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    return size && size < path.size() ? std::wstring(path.data(), size) : std::wstring{};
}
std::wstring process_path(HANDLE process) {
    std::array<wchar_t, 32768> path{};
    DWORD size = static_cast<DWORD>(path.size());
    return QueryFullProcessImageNameW(process, 0, path.data(), &size)
        ? std::wstring(path.data(), size) : std::wstring{};
}
std::wstring error_text(DWORD code) {
    wchar_t* message = nullptr;
    const DWORD count = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, reinterpret_cast<LPWSTR>(&message), 0, nullptr);
    std::wstring result = count ? std::wstring(message, count) : L"Windows error " + std::to_wstring(code);
    if (message) LocalFree(message);
    return result;
}
bool file_hash_matches(const std::wstring& path, std::string_view expected, bool& matches) {
    matches = false;
    if (expected.size() != 64) return false;
    Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (file.value == INVALID_HANDLE_VALUE) return false;
    struct Hash {
        BCRYPT_ALG_HANDLE algorithm = nullptr;
        BCRYPT_HASH_HANDLE hash = nullptr;
        std::vector<unsigned char> object;
        ~Hash() {
            if (hash) BCryptDestroyHash(hash);
            if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
        }
    } handles;
    if (BCryptOpenAlgorithmProvider(&handles.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return false;
    DWORD length = 0, returned = 0;
    if (BCryptGetProperty(handles.algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&length),
                           sizeof(length), &returned, 0) < 0) return false;
    handles.object.resize(length);
    if (BCryptCreateHash(handles.algorithm, &handles.hash, handles.object.data(), length, nullptr, 0, 0) < 0)
        return false;
    std::array<unsigned char, 65536> buffer{};
    for (;;) {
        DWORD count = 0;
        if (!ReadFile(file.value, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr)) return false;
        if (count == 0) break;
        if (BCryptHashData(handles.hash, buffer.data(), count, 0) < 0) return false;
    }
    std::array<unsigned char, 32> digest{};
    if (BCryptFinishHash(handles.hash, digest.data(), static_cast<ULONG>(digest.size()), 0) < 0) return false;
    constexpr char hex[] = "0123456789abcdef";
    for (std::size_t i = 0; i < digest.size(); ++i)
        if (hex[digest[i] >> 4] != expected[i * 2] || hex[digest[i] & 15] != expected[i * 2 + 1]) return true;
    matches = true;
    return true;
}
HWND control(HWND parent, const wchar_t* kind, const wchar_t* text, DWORD style,
             int id, int x, int y, int width, int height) {
    HWND child = CreateWindowExW(0, kind, text, WS_CHILD | WS_VISIBLE | style,
        x, y, width, height, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(parent, GWLP_HINSTANCE)), nullptr);
    if (child) SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    return child;
}
}
