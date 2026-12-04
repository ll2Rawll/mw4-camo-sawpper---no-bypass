#pragma once
#include <cstdint>

// Windows x64 host API. The host loads the DLL normally and calls Initialize
// outside DllMain, after normal module initialization. camo_launcher supplies a
// loading path. These controls never call game functions on the caller thread.
#if defined(CAMO_RUNTIME_EXPORTS)
#define CAMO_API extern "C" __declspec(dllexport)
#elif defined(_WIN32)
#define CAMO_API extern "C" __declspec(dllimport)
#else
#define CAMO_API extern "C"
#endif

enum class CamoRuntimeStatus : std::uint32_t {
    ready = 0, not_initialized = 1, wrong_build = 2, file_error = 3,
    memory_unavailable = 4, signature_mismatch = 5, hook_error = 6,
    disabled = 7, no_loaded_camo = 8, invalid_selection = 9,
    invalid_models = 10, stopped = 11
};

CAMO_API std::uint32_t CamoInitialize();
CAMO_API bool CamoSelectId(std::uint32_t id);
CAMO_API bool CamoSelectNext();
CAMO_API void CamoDisable();
CAMO_API std::uint32_t CamoShutdown();
CAMO_API std::uint32_t CamoGetStatus();
CAMO_API std::uint32_t CamoGetSelectedId();
CAMO_API std::uint32_t CamoGetLoadedCount();
CAMO_API std::uint64_t CamoGetAppliedRebuildCount();
CAMO_API std::uint32_t CamoGetPendingAction();
#if defined(_WIN32)
// DWORD-compatible thread entry: initialize, open/reopen the controls, return
// runtime status (12 = window error, 13 = startup pending). Never call in DllMain.
CAMO_API std::uint32_t __stdcall CamoOpenPlayerInterface(void* reserved);
#endif
