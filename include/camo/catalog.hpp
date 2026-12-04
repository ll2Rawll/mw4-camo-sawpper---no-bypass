#pragma once
#include <cstdint>

namespace camo {
constexpr std::uint32_t max_camo_slots = 8191;
constexpr std::uint64_t default_camo_hash = 0x7e0137d62354adf9ULL;
struct CamoAsset { std::uint64_t address; std::uint64_t name_hash; };
using AssetReader = bool (*)(void*, std::uint32_t, CamoAsset&);
struct CamoChoice { std::uint32_t id = 0; std::uint64_t address = 0; };

// The accessor supplies valid, current asset data. Slot zero is reserved; holes
// and the reported default sentinel are skipped. No game pointers are cached.
CamoChoice find_loaded_camo(std::uint32_t count, std::uint32_t id,
                            AssetReader read, void* context);
CamoChoice next_loaded_camo(std::uint32_t count, std::uint32_t current,
                            AssetReader read, void* context);
} // namespace camo
