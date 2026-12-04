#include "camo/catalog.hpp"

namespace camo {
CamoChoice find_loaded_camo(std::uint32_t count, std::uint32_t id,
                            AssetReader read, void* context) {
    if (!read || count < 2 || count > max_camo_slots || id == 0 || id >= count)
        return {};
    CamoAsset asset{};
    if (!read(context, id, asset) || asset.address == 0 ||
        (asset.name_hash & 0x7fffffffffffffffULL) == default_camo_hash)
        return {};
    return {id, asset.address};
}
CamoChoice next_loaded_camo(std::uint32_t count, std::uint32_t current,
                            AssetReader read, void* context) {
    if (!read || count < 2 || count > max_camo_slots) return {};
    std::uint32_t id = current < count ? current : 0;
    for (std::uint32_t checked = 0; checked < count - 1; ++checked) {
        id = id + 1 >= count ? 1 : id + 1;
        const auto choice = find_loaded_camo(count, id, read, context);
        if (choice.address != 0) return choice;
    }
    return {};
}
} // namespace camo
