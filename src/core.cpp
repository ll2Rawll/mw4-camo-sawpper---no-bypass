#include "camo/core.hpp"

#include <array>
#include <cstring>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace camo {
namespace {
void check_range(std::size_t size, std::size_t offset, std::size_t length) {
    if (offset > size || length > size - offset)
        throw std::out_of_range("Requested field exceeds buffer");
}
void check_view(const void* data, std::size_t size) {
    if (!data && size != 0) throw std::invalid_argument("Null buffer with nonzero size");
}
int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    throw std::invalid_argument("Invalid hexadecimal pattern byte");
}
}

Pattern parse_pattern(std::string_view text) {
    std::istringstream input{std::string(text)};
    Pattern result;
    std::string token;
    bool has_literal = false;
    while (input >> token) {
        if (token == "?" || token == "??") result.push_back(-1);
        else {
            if (token.size() != 2) throw std::invalid_argument("Use two hex digits or ? per byte");
            result.push_back(hex_digit(token[0]) * 16 + hex_digit(token[1]));
            has_literal = true;
        }
    }
    if (!has_literal) throw std::invalid_argument("Pattern must include a literal byte");
    return result;
}

std::size_t find_unique(Bytes image, const Pattern& pattern) {
    check_view(image.data, image.size);
    if (pattern.empty()) throw std::invalid_argument("Empty pattern");
    bool literal = false;
    for (int byte : pattern) {
        if (byte < -1 || byte > 255) throw std::invalid_argument("Invalid pattern byte");
        literal = literal || byte >= 0;
    }
    if (!literal) throw std::invalid_argument("Wildcard-only pattern");
    if (pattern.size() > image.size) throw std::runtime_error("Pattern not found");
    bool found = false;
    std::size_t result = 0;
    for (std::size_t offset = 0; offset <= image.size - pattern.size(); ++offset) {
        bool matches = true;
        for (std::size_t j = 0; j < pattern.size(); ++j) {
            if (pattern[j] >= 0 && std::to_integer<int>(image.data[offset + j]) != pattern[j]) {
                matches = false;
                break;
            }
        }
        if (matches) {
            if (found) throw std::runtime_error("Ambiguous pattern: multiple matches");
            found = true;
            result = offset;
        }
    }
    if (!found) throw std::runtime_error("Pattern not found");
    return result;
}

std::int32_t read_i32_le(Bytes image, std::size_t offset) {
    check_view(image.data, image.size);
    check_range(image.size, offset, 4);
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i)
        value |= std::to_integer<std::uint32_t>(image.data[offset + i]) << (8 * i);
    const auto signed_value = value <= 0x7fffffffU
        ? static_cast<std::int64_t>(value)
        : static_cast<std::int64_t>(value) - 0x100000000LL;
    return static_cast<std::int32_t>(signed_value);
}

std::size_t resolve_e8(Bytes image, std::size_t instruction_offset) {
    check_view(image.data, image.size);
    check_range(image.size, instruction_offset, 5);
    if (image.data[instruction_offset] != std::byte{0xe8})
        throw std::invalid_argument("Expected E8 rel32 call instruction");
    const auto displacement = static_cast<std::int64_t>(read_i32_le(image, instruction_offset + 1));
    const auto next = instruction_offset + 5;
    std::size_t target;
    if (displacement < 0) {
        const auto distance = static_cast<std::uint64_t>(-displacement);
        if (distance > next) throw std::out_of_range("Call target is before image");
        target = next - static_cast<std::size_t>(distance);
    } else {
        const auto distance = static_cast<std::uint64_t>(displacement);
        if (distance >= image.size - next) throw std::out_of_range("Call target is outside image");
        target = next + static_cast<std::size_t>(distance);
    }
    if (target >= image.size) throw std::out_of_range("Call target is outside image");
    return target;
}

void apply_camo(MutableBytes models, std::size_t count,
                ModelLayout layout, std::uint64_t camo_address) {
    check_view(models.data, models.size);
    if (layout.stride == 0) throw std::invalid_argument("Model stride is unconfigured");
    check_range(layout.stride, layout.camo_offset, sizeof(camo_address));
    check_range(layout.stride, layout.flag_offset, 1);
    if (layout.flag_offset >= layout.camo_offset &&
        layout.flag_offset - layout.camo_offset < sizeof(camo_address))
        throw std::invalid_argument("Camo pointer and flag overlap");
    if (camo_address == 0) throw std::invalid_argument("Null camo address");
    if (count > models.size / layout.stride)
        throw std::out_of_range("Model array is shorter than count times stride");
    // Explicit little-endian bytes avoid alignment and type-aliasing assumptions.
    std::byte encoded[8];
    for (unsigned i = 0; i < 8; ++i)
        encoded[i] = static_cast<std::byte>((camo_address >> (8 * i)) & 0xffU);
    for (std::size_t i = 0; i < count; ++i) {
        auto* model = models.data + i * layout.stride;
        std::memcpy(model + layout.camo_offset, encoded, sizeof(encoded));
        model[layout.flag_offset] = std::byte{1};
    }
}

void apply_camo_payload(MutableBytes models, std::size_t count,
                        CamoPayloadLayout layout, CamoPayload payload) {
    check_view(models.data, models.size);
    if (layout.stride == 0) throw std::invalid_argument("Model stride is unconfigured");
    constexpr std::size_t payload_size = 24;
    check_range(layout.stride, layout.payload_offset, payload_size);
    if (payload.camo_address == 0) throw std::invalid_argument("Null camo address");
    if (count > models.size / layout.stride)
        throw std::out_of_range("Model array is shorter than count times stride");

    std::array<std::byte, payload_size> encoded{};
    for (unsigned i = 0; i < 8; ++i) {
        encoded[i] = static_cast<std::byte>((payload.camo_address >> (8 * i)) & 0xffU);
        encoded[16 + i] = static_cast<std::byte>((payload.extra >> (8 * i)) & 0xffU);
    }
    encoded[8] = std::byte{1};
    encoded[9] = static_cast<std::byte>(payload.mode);
    for (std::size_t i = 0; i < count; ++i) {
        auto* target = models.data + i * layout.stride + layout.payload_offset;
        std::memcpy(target, encoded.data(), encoded.size());
    }
}

void request_refresh(MutableBytes cg, std::size_t field_offset) {
    check_view(cg.data, cg.size);
    check_range(cg.size, field_offset, 1);
    cg.data[field_offset] = std::byte{1};
}

CamoCycle::CamoCycle(std::vector<int> ids) : ids_(std::move(ids)) {
    if (ids_.empty()) throw std::invalid_argument("Supply at least one camo ID");
    for (int id : ids_) if (id < 0) throw std::invalid_argument("Negative camo ID");
}
int CamoCycle::current() const noexcept { return ids_[index_]; }
int CamoCycle::next() noexcept {
    index_ = index_ == ids_.size() - 1 ? 0 : index_ + 1;
    return current();
}
} // namespace camo
