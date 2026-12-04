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
// Legacy pointer/flag-only operation: insufficient for the newly reported
// 24-byte payload. It leaves other fields untouched. Prefer apply_camo_payload
// when the full payload layout and values have been established.
void apply_camo(MutableBytes models, std::size_t count,
                ModelLayout layout, std::uint64_t camo_address);

struct CamoPayloadLayout {
    std::size_t stride;
    std::size_t payload_offset;
};

// Values must come from a validated caller/initializer; their game semantics
// are not established by this library. No implicit mode/extra defaults.
struct CamoPayload {
    std::uint64_t camo_address;
    // Supplemental report identifies these as numFilterModels and XModel**.
    // Names retained for source compatibility with the first report's API.
    std::uint8_t mode;
    std::uint64_t extra;
};

// Serializes a complete 24-byte little-endian payload: pointer at +0, enabled
// byte at +8 (1), mode at +9, zeroed reserved bytes +10..+15, extra at +16.
// Does not memcpy the C++ struct (whose padding is implementation-dependent).
// Caller must verify that all 24 bytes belong to this payload on its build.
// All checks precede writes; this is not atomic or thread-safe.
void apply_camo_payload(MutableBytes models, std::size_t count,
                        CamoPayloadLayout layout, CamoPayload payload);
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
