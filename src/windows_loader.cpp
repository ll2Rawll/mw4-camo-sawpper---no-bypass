#include "camo/windows_loader.hpp"
#include <tlhelp32.h>
#include <psapi.h>
#include <array>
#include <algorithm>

namespace camo::win {
namespace {
LoadResult failure(DWORD error, const wchar_t* step, bool loaded = false) {
    return {error, 0, loaded, std::wstring(step) + L": " + error_text(error)};
}
std::wstring basename(const std::wstring& path) { return path.substr(path.find_last_of(L"/\\") + 1); }
bool same_file(const std::wstring& left, const std::wstring& right) {
    if (_wcsicmp(left.c_str(), right.c_str()) == 0) return true;
    // GetModuleFileName/Toolhelp can report different long/short names for the
    // same DLL. Compare file identities instead of rejecting valid aliases.
    Handle a(CreateFileW(left.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, 0, nullptr));
    Handle b(CreateFileW(right.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, 0, nullptr));
    BY_HANDLE_FILE_INFORMATION ia{}, ib{};
    return a.value != INVALID_HANDLE_VALUE && b.value != INVALID_HANDLE_VALUE &&
        GetFileInformationByHandle(a.value, &ia) && GetFileInformationByHandle(b.value, &ib) &&
        ia.dwVolumeSerialNumber == ib.dwVolumeSerialNumber &&
        ia.nFileIndexHigh == ib.nFileIndexHigh && ia.nFileIndexLow == ib.nFileIndexLow;
}
struct Module { std::uintptr_t base = 0; DWORD size = 0; std::wstring path; DWORD error = 0; };
Module remote_module(HANDLE process, DWORD pid, const std::wstring& name) {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid));
    if (snapshot.value == INVALID_HANDLE_VALUE) return {0, 0, {}, GetLastError()};
    MODULEENTRY32W item{};
    item.dwSize = sizeof(item);
    if (Module32FirstW(snapshot.value, &item)) do {
        if (_wcsicmp(item.szModule, name.c_str()) == 0) {
            // Toolhelp's szExePath can contain a lossy ANSI conversion even in
            // MODULEENTRY32W. Query the full Unicode path through PSAPI instead.
            std::array<wchar_t, 32768> path{};
            const auto length = GetModuleFileNameExW(process, item.hModule, path.data(), static_cast<DWORD>(path.size()));
            if (!length) return {0, 0, {}, GetLastError()};
            if (length >= path.size()) return {0, 0, {}, ERROR_INSUFFICIENT_BUFFER};
            return {reinterpret_cast<std::uintptr_t>(item.modBaseAddr), item.modBaseSize, std::wstring(path.data(), length), 0};
        }
    } while (Module32NextW(snapshot.value, &item));
    const auto error = GetLastError();
    if (error != ERROR_NO_MORE_FILES) return {0, 0, {}, error};
    return {};
}
bool read_remote(HANDLE process, std::uintptr_t address, void* data, std::size_t size) {
    SIZE_T read = 0;
    return ReadProcessMemory(process, reinterpret_cast<void*>(address), data, size, &read) && read == size;
}
struct LocalImage {
    HMODULE module = nullptr;
    ~LocalImage() { if (module) FreeLibrary(module); }
};
bool x64_process(HANDLE process) {
    USHORT machine = 0, native = 0;
    return IsWow64Process2(process, &machine, &native) && machine == IMAGE_FILE_MACHINE_UNKNOWN &&
        native == IMAGE_FILE_MACHINE_AMD64;
}
}
LoadResult load_component(HANDLE process, DWORD pid, const std::wstring& dll,
                          const char* entry, DWORD timeout_ms) {
    if (!process || GetProcessId(process) != pid || !x64_process(process))
        return failure(ERROR_BAD_EXE_FORMAT, L"The target must be a Windows x64 process");
    // Map only for export/PE metadata. Never execute this DLL in the launcher.
    LocalImage image;
    image.module = LoadLibraryExW(dll.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!image.module) return failure(GetLastError(), L"Cannot inspect the adjacent runtime DLL");
    const auto local_base = reinterpret_cast<std::uintptr_t>(image.module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(local_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(local_base + static_cast<std::uintptr_t>(dos->e_lfanew));
    if (nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        return failure(ERROR_BAD_EXE_FORMAT, L"The runtime DLL must be x64");
    const auto address = reinterpret_cast<std::uintptr_t>(GetProcAddress(image.module, entry));
    const auto& exports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (address < local_base || address - local_base >= nt->OptionalHeader.SizeOfImage ||
        (address - local_base >= exports.VirtualAddress && address - local_base - exports.VirtualAddress < exports.Size))
        return failure(ERROR_PROC_NOT_FOUND, L"The runtime entry point is missing or forwarded");
    const auto rva = address - local_base;
    const auto dll_path = module_path(image.module);
    Module remote = remote_module(process, pid, basename(dll_path));
    if (remote.error) return failure(remote.error, L"Cannot inspect the target's loaded modules");
    if (remote.base && !same_file(remote.path, dll_path))
        return {ERROR_ALREADY_EXISTS, 0, true, L"A different DLL path is already loaded: " + remote.path + L"\nExpected: " + dll_path + L"\nRestart the game before loading this package."};
    if (!remote.base) {
        const auto load = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
        HMODULE owner = nullptr;
        if (!load || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(load), &owner)) return failure(GetLastError(), L"Cannot resolve the Windows loader");
        const auto owner_path = module_path(owner);
        const auto remote_owner = remote_module(process, pid, basename(owner_path));
        if (remote_owner.error) return failure(remote_owner.error, L"Cannot inspect the target Windows loader");
        if (!remote_owner.base || !same_file(owner_path, remote_owner.path))
            return failure(ERROR_MOD_NOT_FOUND, L"The target Windows loader does not match");
        const auto loader_rva = reinterpret_cast<std::uintptr_t>(load) - reinterpret_cast<std::uintptr_t>(owner);
        if (loader_rva >= remote_owner.size) return failure(ERROR_INVALID_ADDRESS, L"Invalid Windows loader address");
        const auto bytes = (dll_path.size() + 1) * sizeof(wchar_t);
        void* path = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!path) return failure(GetLastError(), L"Windows refused the DLL path allocation");
        SIZE_T written = 0;
        if (!WriteProcessMemory(process, path, dll_path.c_str(), bytes, &written) || written != bytes) {
            const auto error = GetLastError();
            VirtualFreeEx(process, path, 0, MEM_RELEASE);
            return failure(error, L"Windows refused the DLL path write");
        }
        Handle thread(CreateRemoteThread(process, nullptr, 0,
            reinterpret_cast<LPTHREAD_START_ROUTINE>(remote_owner.base + loader_rva), path, 0, nullptr));
        if (!thread.value) {
            const auto error = GetLastError();
            VirtualFreeEx(process, path, 0, MEM_RELEASE);
            return failure(error, L"Windows refused DLL loading");
        }
        const DWORD wait = WaitForSingleObject(thread.value, timeout_ms);
        if (wait != WAIT_OBJECT_0) {
            // A pending loader may still read this path: retain it until process
            // exit rather than freeing memory beneath the running thread.
            return failure(wait == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError(),
                           L"DLL loading did not finish; do not repeatedly retry in this session");
        }
        VirtualFreeEx(process, path, 0, MEM_RELEASE);
        // A thread exit code is only 32 bits. Never treat it as an x64 HMODULE.
        remote = remote_module(process, pid, basename(dll_path));
        if (remote.error) return failure(remote.error, L"Cannot verify the loaded DLL");
        if (!remote.base) return failure(ERROR_DLL_INIT_FAILED, L"The DLL did not load; check its x64 Visual C++ runtime dependencies");
    }
    if (!same_file(remote.path, dll_path))
        return {ERROR_ALREADY_EXISTS, 0, true, L"The loaded DLL path differs: " + remote.path + L"\nExpected: " + dll_path + L"\nRestart the game before loading this package."};
    IMAGE_DOS_HEADER remote_dos{};
    IMAGE_NT_HEADERS64 remote_nt{};
    if (!read_remote(process, remote.base, &remote_dos, sizeof(remote_dos)) || remote_dos.e_magic != IMAGE_DOS_SIGNATURE ||
        remote_dos.e_lfanew < 0 || static_cast<std::size_t>(remote_dos.e_lfanew) + sizeof(remote_nt) > remote.size ||
        !read_remote(process, remote.base + static_cast<std::uintptr_t>(remote_dos.e_lfanew), &remote_nt, sizeof(remote_nt)) ||
        remote_nt.Signature != IMAGE_NT_SIGNATURE || remote_nt.FileHeader.TimeDateStamp != nt->FileHeader.TimeDateStamp ||
        remote_nt.OptionalHeader.SizeOfImage != nt->OptionalHeader.SizeOfImage || rva >= remote.size)
        return failure(ERROR_REVISION_MISMATCH, L"The loaded DLL differs from this package; restart the game", true);
    Handle start(CreateRemoteThread(process, nullptr, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(remote.base + rva), nullptr, 0, nullptr));
    if (!start.value) return failure(GetLastError(), L"Windows refused to open the controls", true);
    const DWORD wait = WaitForSingleObject(start.value, timeout_ms);
    if (wait != WAIT_OBJECT_0) return failure(wait == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError(), L"Control startup is still pending", true);
    DWORD status = 0;
    if (!GetExitCodeThread(start.value, &status)) return failure(GetLastError(), L"Cannot read control startup status", true);
    return {0, status, true, L""};
}
LoadResult open_player_controls(DWORD pid, const std::wstring& dll) {
    Handle process(OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
                               PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid));
    if (!process.value) return failure(GetLastError(), L"Windows refused access to the selected process");
    const auto path = process_path(process.value);
    if (path.empty() || _wcsicmp(basename(path).c_str(), L"cod.exe") != 0)
        return failure(ERROR_INVALID_NAME, L"Select the running cod.exe process");
    bool matches = false;
    if (!file_hash_matches(path, steam_sha256, matches))
        return failure(ERROR_READ_FAULT, L"Could not verify the game executable");
    if (!matches) return failure(ERROR_REVISION_MISMATCH, L"This executable is not the supported Steam build");
    return load_component(process.value, pid, dll, "CamoOpenPlayerInterface");
}
}
