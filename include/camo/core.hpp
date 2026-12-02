#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace camo {

// Views must refer to valid, readable/writable memory for their entire lifetime.
// Length checks cannot establish whether an arbitrary game pointer is valid.
struct Bytes { const std::byte* data; std::size_t size; };
struct MutableBytes { std::byte* data; std::size_t size; };
using Pattern = std::vector<int>; // -1 is a wildcard.

Pattern parse_pattern(std::string_view text);
// Reject zero matches AND ambiguous matches; never silently take the first hit.
std::size_t find_unique(Bytes image, const Pattern& pattern);
std::int32_t read_i32_le(Bytes image, std::size_t offset);
// Input must be a contiguous, flat mapped image, not raw PE file layout.
std::size_t resolve_e8(Bytes image, std::size_t instruction_offset);

struct ModelLayout {
    std::size_t stride;
    std::size_t camo_offset;
    std::size_t flag_offset;
};

// Fixed 64-bit camo address, matching the x64 layout under investigation.
// All layout and capacity checks occur before any write. Throws on invalid input.
void apply_camo(MutableBytes models, std::size_t count,
                ModelLayout layout, std::uint64_t camo_address);
void request_refresh(MutableBytes cg, std::size_t field_offset);

// Call from one owning game thread. IDs are caller-provided, not game-validated.
class CamoCycle {
public:
    explicit CamoCycle(std::vector<int> ids);
    int current() const noexcept;
    int next() noexcept;
private:
    std::vector<int> ids_;
    std::size_t index_ = 0;
};

} // namespace camo
