// Experimental Steam A142B0C7 natural-rebuild integration. Report-derived,
// not verified in-game. There is no forced refresh or protected-pointer access.
#include <windows.h>
#include <bcrypt.h>
#include <MinHook.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string_view>
#include <vector>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#include "camo/core.hpp"
#include "camo/catalog.hpp"
#include "camo/runtime_api.hpp"

namespace {
using Status = CamoRuntimeStatus;
using OverrideFn = void (*)(void*, void*, int);
constexpr std::size_t image_size = 0x14ea7000;
constexpr std::uintptr_t lookup_rva = 0x02b22a90;
constexpr std::uintptr_t caller_rva = 0x06e8d820;
constexpr std::uintptr_t override_rva = 0x0b0e4990;
constexpr std::array<std::uintptr_t, 2> builder_calls{0x05ecbd71, 0x0642b7b8};
constexpr char expected_hash[] = "a142b0c7f3caf01f845e0c011dbf14f8224b612602f513966ae39278b909ad77";
constexpr char lookup_pattern[] = "85 C9 74 0B 3B 0D ? ? ? ? 72 09 31 C0 C3 8B 0D ? ? ? ? 48 8B 05 ? ? ? ? 89 C9 48 8B 04 C8 C3";
constexpr char caller_pattern[] = "56 48 83 EC 20 48 8B 42 08 48 C1 E8 15 66 25 FF 1F 74 24 0F B7 C0 48 89 CE 89 C1 E8 ? ? ? ? 48 83 C6 10 8B 90 50 01 00 00";
constexpr char override_pattern[] = "41 57 41 56 41 54 56 57 55 53 48 83 EC 20 44 89 C3 48 89 D7 48 89 CE 48 8B 05 ? ? ? ? 80 78 28 01 75 2E 48 85 FF 74 59 85 DB 74 55 89 D8 48 C1 E0 04 48 8D 04 80 31 C9";

SRWLOCK lifecycle_lock = SRWLOCK_INIT;
SRWLOCK selection_lock = SRWLOCK_INIT;
struct Lock {
    SRWLOCK* value;
    explicit Lock(SRWLOCK& lock) : value(&lock) { AcquireSRWLockExclusive(value); }
    ~Lock() { ReleaseSRWLockExclusive(value); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
};
std::atomic<bool> ready{false};
std::atomic<std::uint32_t> status{static_cast<std::uint32_t>(Status::not_initialized)};
std::atomic<std::uint32_t> selected_id{0}, loaded_count{0};
std::atomic<std::uint64_t> applied{0}, command{0};
bool permanently_stopped = false;
OverrideFn original = nullptr;
std::uintptr_t module_base = 0, count_address = 0, table_address = 0;

std::uint32_t set_status(Status value) {
    const auto code = static_cast<std::uint32_t>(value);
    status.store(code);
    return code;
}
bool copy_memory(std::uintptr_t address, void* output, std::size_t size) {
    SIZE_T copied = 0;
    if (!address || size > std::numeric_limits<std::uintptr_t>::max() - address) return false;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                             output, size, &copied) != FALSE && copied == size;
}
template<class T> bool read(std::uintptr_t address, T& value) {
    return copy_memory(address, &value, sizeof(value));
}
bool in_image(std::uintptr_t address, std::size_t length) {
    if (address < module_base) return false;
    const auto offset = address - module_base;
    return offset <= image_size && length <= image_size - offset;
}
bool pattern_at(std::uintptr_t rva, std::string_view pattern_text) {
    const auto pattern = camo::parse_pattern(pattern_text);
    if (rva >= image_size || pattern.size() > image_size - rva) return false;
    std::vector<std::byte> bytes(pattern.size());
    if (!copy_memory(module_base + rva, bytes.data(), bytes.size())) return false;
    for (std::size_t i = 0; i < pattern.size(); ++i)
        if (pattern[i] >= 0 && std::to_integer<int>(bytes[i]) != pattern[i]) return false;
    return true;
}
std::uintptr_t relative_target(std::uintptr_t instruction, std::size_t displacement_offset,
                               std::size_t length) {
    std::int32_t displacement = 0;
    if (!in_image(instruction, length) || !read(instruction + displacement_offset, displacement)) return 0;
    const auto target = static_cast<std::int64_t>(instruction + length) + displacement;
    return target > 0 && in_image(static_cast<std::uintptr_t>(target), 1)
        ? static_cast<std::uintptr_t>(target) : 0;
}
bool expected_call(std::uintptr_t rva, std::uintptr_t target_rva) {
    unsigned char opcode = 0;
    return read(module_base + rva, opcode) && opcode == 0xe8 &&
        relative_target(module_base + rva, 1, 5) == module_base + target_rva;
}

struct HashHandles {
    HANDLE file = INVALID_HANDLE_VALUE;
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::vector<unsigned char> object;
    ~HashHandles() {
        if (hash) BCryptDestroyHash(hash);
        if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    }
};
Status verify_file_hash() {
    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) return Status::file_error;
    HashHandles handles;
    handles.file = CreateFileW(path.data(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handles.file == INVALID_HANDLE_VALUE) return Status::file_error;
    if (BCryptOpenAlgorithmProvider(&handles.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return Status::file_error;
    DWORD object_size = 0, returned = 0;
    if (BCryptGetProperty(handles.algorithm, BCRYPT_OBJECT_LENGTH,
                          reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size), &returned, 0) < 0)
        return Status::file_error;
    handles.object.resize(object_size);
    if (BCryptCreateHash(handles.algorithm, &handles.hash, handles.object.data(), object_size, nullptr, 0, 0) < 0)
        return Status::file_error;
    Status result = Status::ready;
    std::array<unsigned char, 65536> buffer{};
    DWORD bytes = 0;
    for (;;) {
        if (!ReadFile(handles.file, buffer.data(), static_cast<DWORD>(buffer.size()), &bytes, nullptr)) {
            result = Status::file_error;
            break;
        }
        if (bytes == 0) break;
        if (BCryptHashData(handles.hash, buffer.data(), bytes, 0) < 0) {
            result = Status::file_error;
            break;
        }
    }
    std::array<unsigned char, 32> digest{};
    if (result == Status::ready && BCryptFinishHash(handles.hash, digest.data(), static_cast<ULONG>(digest.size()), 0) < 0)
        result = Status::file_error;
    BCryptDestroyHash(handles.hash);
    handles.hash = nullptr;
    if (result != Status::ready) return result;
    constexpr char hex[] = "0123456789abcdef";
    for (std::size_t i = 0; i < digest.size(); ++i)
        if (hex[digest[i] >> 4] != expected_hash[i * 2] || hex[digest[i] & 15] != expected_hash[i * 2 + 1])
            return Status::wrong_build;
    return Status::ready;
}
bool writable(std::uintptr_t address, std::size_t length) {
    if (!address || length > std::numeric_limits<std::uintptr_t>::max() - address) return false;
    const auto end = address + length;
    while (address < end) {
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info))) return false;
        const DWORD protection = info.Protect & 0xffU;
        if (info.State != MEM_COMMIT || (info.Protect & PAGE_GUARD) != 0 ||
            (protection != PAGE_READWRITE && protection != PAGE_WRITECOPY &&
             protection != PAGE_EXECUTE_READWRITE && protection != PAGE_EXECUTE_WRITECOPY)) return false;
        const auto start = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
        if (info.RegionSize > std::numeric_limits<std::uintptr_t>::max() - start) return false;
        const auto next = start + info.RegionSize;
        if (next <= address) return false;
        address = next < end ? next : end;
    }
    return true;
}
struct Catalog { std::uintptr_t table; };
bool read_asset(void* context, std::uint32_t id, camo::CamoAsset& asset) {
    const auto table = static_cast<Catalog*>(context)->table;
    const auto offset = static_cast<std::uintptr_t>(id) * 8;
    if (table > std::numeric_limits<std::uintptr_t>::max() - offset) return false;
    return read(table + offset, asset.address) && asset.address != 0 &&
        read(static_cast<std::uintptr_t>(asset.address), asset.name_hash);
}

void apply_on_rebuild(void* models, int count) {
    Lock lock(selection_lock);
    if (!ready.load()) return;
    const auto pending = command.exchange(0);
    const auto action = static_cast<std::uint32_t>(pending >> 32);
    if (action == 3) {
        selected_id.store(0);
        set_status(Status::disabled);
        return;
    }
    if (action == 0 && selected_id.load() == 0) return;
    std::uint32_t available = 0;
    Catalog catalog{};
    if (!read(count_address, available) || available < 2 || available > camo::max_camo_slots ||
        !read(table_address, catalog.table) || catalog.table == 0) {
        loaded_count.store(0);
        selected_id.store(0);
        set_status(Status::no_loaded_camo);
        return;
    }
    loaded_count.store(available);
    const auto id = action == 1 ? static_cast<std::uint32_t>(pending) : selected_id.load();
    const auto choice = action == 2
        ? camo::next_loaded_camo(available, selected_id.load(), read_asset, &catalog)
        : camo::find_loaded_camo(available, id, read_asset, &catalog);
    if (choice.address == 0) {
        selected_id.store(0);
        set_status(Status::invalid_selection);
        return;
    }
    selected_id.store(choice.id);
    // The report says the DObj model count is a byte. Reject oversized or empty
    // batches rather than using an unchecked caller count for pointer writes.
    if (!models || count < 1 || count > 255 ||
        !writable(reinterpret_cast<std::uintptr_t>(models), static_cast<std::size_t>(count) * 80)) {
        set_status(Status::invalid_models);
        return;
    }
    camo::apply_camo_payload({static_cast<std::byte*>(models), static_cast<std::size_t>(count) * 80},
                             static_cast<std::size_t>(count), {80, 56}, {choice.address, 0, 0});
    applied.fetch_add(1);
    set_status(Status::ready);
}
void hooked_override(void* object, void* models, int count) {
#if defined(_MSC_VER)
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller = reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    // Only the two weapon-builder call sites documented in the report.
    const bool weapon_builder = caller == module_base + builder_calls[0] + 5 ||
                                caller == module_base + builder_calls[1] + 5;
    if (ready.load() && weapon_builder && object) {
        try { apply_on_rebuild(models, count); }
        catch (...) { set_status(Status::invalid_models); }
    }
    // Always forward the original three arguments exactly once. No timer calls
    // the override on an existing DObj, avoiding repeated node accumulation.
    original(object, models, count);
}
} // namespace

CAMO_API std::uint32_t CamoInitialize() {
    Lock lock(lifecycle_lock);
    if (permanently_stopped) return set_status(Status::stopped);
    if (ready.load()) return static_cast<std::uint32_t>(Status::ready);
    try {
        const auto file_status = verify_file_hash();
        if (file_status != Status::ready) return set_status(file_status);
        module_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS64 nt{};
        if (!read(module_base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0 ||
            static_cast<std::size_t>(dos.e_lfanew) > image_size - sizeof(nt) ||
            !read(module_base + static_cast<std::uintptr_t>(dos.e_lfanew), nt) ||
            nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC || nt.OptionalHeader.SizeOfImage != image_size)
            return set_status(Status::wrong_build);
        if (!pattern_at(lookup_rva, lookup_pattern) || !pattern_at(caller_rva, caller_pattern) ||
            !pattern_at(override_rva, override_pattern) || !expected_call(caller_rva + 27, lookup_rva) ||
            !expected_call(builder_calls[0], override_rva) || !expected_call(builder_calls[1], override_rva))
            return set_status(Status::signature_mismatch);
        // Decode the two globals from the checked lookup instructions.
        count_address = relative_target(module_base + lookup_rva + 4, 2, 6);
        table_address = relative_target(module_base + lookup_rva + 21, 3, 7);
        if (!in_image(count_address, 8) || !in_image(table_address, 8) ||
            count_address != module_base + 0x0cfef43c || table_address != module_base + 0x0cfef430)
            return set_status(Status::signature_mismatch);
        if (MH_Initialize() != MH_OK) return set_status(Status::hook_error);
        void* trampoline = nullptr;
        void* target = reinterpret_cast<void*>(module_base + override_rva);
        if (MH_CreateHook(target, reinterpret_cast<void*>(&hooked_override), &trampoline) != MH_OK) {
            MH_Uninitialize();
            return set_status(Status::hook_error);
        }
        original = reinterpret_cast<OverrideFn>(trampoline);
        // Keep this DLL and its trampoline valid for the process lifetime.
        // Shutdown disables the hook, but deliberately does not free its code
        // while an original call might still be executing on another thread.
        HMODULE self = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(&ready), &self)) {
            MH_RemoveHook(target);
            MH_Uninitialize();
            return set_status(Status::hook_error);
        }
        ready.store(true);
        if (MH_EnableHook(target) != MH_OK) {
            ready.store(false);
            MH_RemoveHook(target);
            MH_Uninitialize();
            return set_status(Status::hook_error);
        }
        set_status(Status::disabled);
        return static_cast<std::uint32_t>(Status::ready);
    } catch (...) { return set_status(Status::memory_unavailable); }
}
CAMO_API bool CamoSelectId(std::uint32_t id) {
    if (!ready.load() || id == 0 || id >= camo::max_camo_slots) return false;
    command.store((std::uint64_t{1} << 32) | id);
    return true;
}
CAMO_API bool CamoSelectNext() {
    if (!ready.load()) return false;
    command.store(std::uint64_t{2} << 32);
    return true;
}
CAMO_API void CamoDisable() {
    command.store(std::uint64_t{3} << 32);
}
CAMO_API std::uint32_t CamoShutdown() {
    Lock lock(lifecycle_lock);
    if (!ready.exchange(false)) return status.load();
    permanently_stopped = true;
    const auto result = MH_DisableHook(reinterpret_cast<void*>(module_base + override_rva));
    Lock selection(selection_lock);
    command.store(0);
    selected_id.store(0);
    loaded_count.store(0);
    return set_status(result == MH_OK ? Status::stopped : Status::hook_error);
}
CAMO_API std::uint32_t CamoGetStatus() { return status.load(); }
CAMO_API std::uint32_t CamoGetSelectedId() { return selected_id.load(); }
CAMO_API std::uint32_t CamoGetLoadedCount() { return loaded_count.load(); }
CAMO_API std::uint64_t CamoGetAppliedRebuildCount() { return applied.load(); }
