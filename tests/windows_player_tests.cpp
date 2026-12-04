#include "camo/windows_loader.hpp"
#include "camo/player_panel.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
int checks = 0;
void check(bool value, const char* message) {
    ++checks;
    if (!value) throw std::runtime_error(message);
}
void diagnose(const camo::win::LoadResult& result) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, result.message.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string message(static_cast<std::size_t>(size > 0 ? size : 1), '\0');
    if (size > 0) WideCharToMultiByte(CP_UTF8, 0, result.message.c_str(), -1, message.data(), size, nullptr, nullptr);
    std::cerr << "Loader error=" << result.error << " status=" << result.component_status << " " << message.c_str() << '\n';
}
std::uint32_t selected = 0, pending = 0, state = 7, selects = 0, nexts = 0;
std::uint64_t applied = 0;
bool select_id(std::uint32_t id) { selected = id; pending = 1; ++selects; return true; }
bool next() { pending = 2; ++nexts; return true; }
void disable() { pending = 3; }
std::uint32_t get_state() { return state; }
std::uint32_t get_selected() { return selected; }
std::uint32_t get_pending() { return pending; }
std::uint32_t get_loaded() { return 6; }
std::uint64_t get_applied() { return applied; }
void screenshot(HWND window) {
    RECT rect{}; GetWindowRect(window, &rect);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = rect.right - rect.left;
    info.bmiHeader.biHeight = -(rect.bottom - rect.top);
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32;
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ previous = bitmap ? SelectObject(dc, bitmap) : nullptr;
    if (bitmap && PrintWindow(window, dc, 0)) {
        BITMAPFILEHEADER header{};
        const auto bytes = static_cast<DWORD>(info.bmiHeader.biWidth * -info.bmiHeader.biHeight * 4);
        header.bfType = 0x4d42;
        header.bfOffBits = sizeof(header) + sizeof(info.bmiHeader);
        header.bfSize = header.bfOffBits + bytes;
        std::ofstream file("player-controls.bmp", std::ios::binary);
        file.write(reinterpret_cast<const char*>(&header), sizeof(header));
        file.write(reinterpret_cast<const char*>(&info.bmiHeader), sizeof(info.bmiHeader));
        file.write(static_cast<const char*>(bits), bytes);
    }
    if (previous) SelectObject(dc, previous);
    if (bitmap) DeleteObject(bitmap);
    DeleteDC(dc); ReleaseDC(nullptr, screen);
}
void panel_tests() {
    using namespace camo::win;
    const PanelApi api{select_id, next, disable, get_state, get_selected, get_loaded, get_pending, get_applied};
    HWND window = create_player_panel(GetModuleHandleW(nullptr), api, true);
    check(window != nullptr, "panel creation");
    ShowWindow(window, SW_SHOW); UpdateWindow(window);
    SetDlgItemTextW(window, camo_id, L"0");
    SendMessageW(window, WM_COMMAND, apply, 0);
    check(selects == 0, "zero rejected");
    SetDlgItemTextW(window, camo_id, L"8191");
    SendMessageW(window, WM_COMMAND, apply, 0);
    check(selects == 0, "oversized ID rejected");
    SetDlgItemTextW(window, camo_id, L"42949672960");
    SendMessageW(window, WM_COMMAND, apply, 0);
    check(selects == 0, "integer overflow rejected");
    SetDlgItemTextW(window, camo_id, L"2");
    SendMessageW(window, WM_COMMAND, apply, 0);
    check(selects == 1 && selected == 2 && pending == 1, "apply queues exact ID");
    wchar_t text[256]{};
    GetDlgItemTextW(window, status, text, 256);
    check(std::wstring(text).find(L"Waiting for a weapon rebuild") != std::wstring::npos, "queued status shown");
    SendMessageW(window, WM_COMMAND, camo::win::next, 0);
    check(nexts == 1 && pending == 2, "next requested");
    SendMessageW(window, WM_COMMAND, camo::win::disable, 0);
    check(pending == 3, "disable requested");
    state = 11; pending = 0;
    SendMessageW(window, WM_TIMER, 1, 0);
    check(!IsWindowEnabled(GetDlgItem(window, apply)), "stopped controls disabled");
    state = 0; applied = 1;
    SendMessageW(window, WM_TIMER, 1, 0);
    screenshot(window);
    DestroyWindow(window);
    window = create_player_panel(GetModuleHandleW(nullptr), api, true);
    check(window != nullptr, "panel reopens");
    DestroyWindow(window);
}
struct Child {
    PROCESS_INFORMATION process{};
    HANDLE stop = nullptr;
    ~Child() {
        if (process.hProcess) {
            if (stop) SetEvent(stop);
            if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0) TerminateProcess(process.hProcess, 1);
            CloseHandle(process.hThread); CloseHandle(process.hProcess);
        }
    }
};
void loader_tests(const std::filesystem::path& host, const std::filesystem::path& fixture, const std::filesystem::path& runtime) {
    using namespace camo::win;
    const auto suffix = std::to_string(GetCurrentProcessId());
    const auto stop_name = "Local\\CamoFixtureStop" + suffix, ready_name = "Local\\CamoFixtureReady" + suffix;
    Handle stop(CreateEventA(nullptr, TRUE, FALSE, stop_name.c_str()));
    Handle ready(CreateEventA(nullptr, TRUE, FALSE, ready_name.c_str()));
    check(stop.value && ready.value, "test synchronization");
    Child child; child.stop = stop.value;
    std::wstring args = L"\"" + host.wstring() + L"\" " + std::wstring(stop_name.begin(), stop_name.end()) + L" " + std::wstring(ready_name.begin(), ready_name.end());
    STARTUPINFOW startup{}; startup.cb = sizeof(startup);
    check(CreateProcessW(host.c_str(), args.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &child.process) != FALSE, "test host starts");
    check(WaitForSingleObject(ready.value, 10000) == WAIT_OBJECT_0, "test host ready");
    const auto folder = std::filesystem::temp_directory_path() / (L"camo loader \u03a9 " + std::to_wstring(GetCurrentProcessId()));
    std::filesystem::create_directories(folder);
    const auto copied = folder / L"camo_loader_fixture.dll";
    std::filesystem::copy_file(fixture, copied, std::filesystem::copy_options::overwrite_existing);
    auto result = load_component(child.process.hProcess, child.process.dwProcessId, copied.wstring(), "CamoFixtureStart");
    if (result.error) diagnose(result);
    check(result.error == 0 && result.loaded && result.component_status == 42, "load x64 fixture from Unicode path and call export");
    result = load_component(child.process.hProcess, child.process.dwProcessId, copied.wstring(), "CamoFixtureStart");
    if (result.error || result.component_status != 42) diagnose(result);
    check(result.error == 0 && result.component_status == 42, "existing DLL reused");
    result = load_component(child.process.hProcess, child.process.dwProcessId, copied.wstring(), "MissingExport");
    check(result.error == ERROR_PROC_NOT_FOUND, "missing export rejected");
    result = load_component(child.process.hProcess, child.process.dwProcessId, (folder/L"missing.dll").wstring(), "CamoFixtureStart");
    check(result.error != 0, "missing DLL rejected");
    result = open_player_controls(child.process.dwProcessId, runtime.wstring());
    check(result.error != 0, "production loader rejects unrelated executable");
    result = load_component(child.process.hProcess, child.process.dwProcessId, runtime.wstring(), "CamoOpenPlayerInterface");
    check(result.error == 0 && result.component_status == 2, "runtime bootstrap rejects unrelated host after loading");
    SetEvent(stop.value);
    check(WaitForSingleObject(child.process.hProcess, 5000) == WAIT_OBJECT_0, "test host exits cleanly");
    std::filesystem::remove_all(folder);
}
}
int main(int argc, char** argv) {
    try {
        check(argc == 4, "fixture arguments");
        const auto sample = std::filesystem::temp_directory_path() / (L"camo-hash-" + std::to_wstring(GetCurrentProcessId()) + L".txt");
        { std::ofstream file(sample, std::ios::binary); file << "abc"; }
        bool matches = false;
        check(camo::win::file_hash_matches(sample.wstring(), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", matches) && matches, "known SHA-256 matches");
        check(camo::win::file_hash_matches(sample.wstring(), camo::win::steam_sha256, matches) && !matches, "different SHA-256 rejected");
        std::filesystem::remove(sample);
        check(!camo::win::file_hash_matches(sample.wstring(), camo::win::steam_sha256, matches), "unreadable hash input rejected");
        panel_tests();
        loader_tests(argv[1], argv[2], argv[3]);
        std::cout << checks << " Windows UI/loading checks passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; return 1; }
}
