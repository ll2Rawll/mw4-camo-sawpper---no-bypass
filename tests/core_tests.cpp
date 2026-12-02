#include "camo/core.hpp"

#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
int checks = 0;
void check(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
template<class Function> void rejects(Function function, const char* message) {
    bool rejected = false;
    try { function(); } catch (const std::exception&) { rejected = true; }
    check(rejected, message);
}
void pattern_tests() {
    const std::array<std::byte, 12> image{
        std::byte{0x90}, std::byte{0xe8}, std::byte{2}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0xaa}, std::byte{0xbb},
        std::byte{0xcc}, std::byte{0x90}, std::byte{0xaa}, std::byte{0xbb}};
    const camo::Bytes view{image.data(), image.size()};
    check(camo::find_unique(view, camo::parse_pattern("E8 ? ?? 00 00")) == 1, "Wildcard match");
    check(camo::resolve_e8(view, 1) == 8, "Positive rel32 target");
    check(camo::find_unique(view, camo::parse_pattern("cc 90 aa BB")) == 8, "Last valid match");
    rejects([&] { camo::find_unique(view, camo::parse_pattern("AA BB")); }, "Ambiguous match rejected");
    rejects([&] { camo::find_unique(view, camo::parse_pattern("FF")); }, "Absent match rejected");
    rejects([] { camo::parse_pattern("E8 + 21"); }, "Offset annotations are not pattern bytes");
    rejects([] { camo::parse_pattern("? ??"); }, "Wildcard-only pattern rejected");
    rejects([] { camo::parse_pattern(""); }, "Empty pattern rejected");
    rejects([] { camo::parse_pattern("GG"); }, "Malformed hex rejected");
    rejects([&] { camo::resolve_e8(view, 0); }, "Wrong opcode rejected");
    rejects([&] { camo::read_i32_le(view, 9); }, "Truncated field rejected");
    rejects([&] { camo::resolve_e8(view, 10); }, "Truncated instruction rejected");
    rejects([&] { camo::find_unique(view, {256}); }, "Invalid constructed pattern rejected");
    rejects([] { camo::find_unique({nullptr, 4}, {1}); }, "Null image rejected");
    rejects([] { camo::find_unique({nullptr, 0}, {1}); }, "Empty image rejected");

    const std::array<std::byte, 5> backward{
        std::byte{0xe8}, std::byte{0xfb}, std::byte{0xff}, std::byte{0xff}, std::byte{0xff}};
    check(camo::resolve_e8({backward.data(), backward.size()}, 0) == 0, "Negative rel32 target");
    check(camo::read_i32_le({backward.data(), backward.size()}, 1) == -5, "Signed displacement");
    auto outside = backward;
    outside[1] = std::byte{0xfa};
    rejects([&] { camo::resolve_e8({outside.data(), outside.size()}, 0); }, "Before-image target rejected");
    outside[1] = std::byte{0};
    outside[2] = outside[3] = outside[4] = std::byte{0};
    rejects([&] { camo::resolve_e8({outside.data(), outside.size()}, 0); }, "One-past-image target rejected");
}
void override_tests() {
    // Synthetic fixture only. This layout is NOT asserted to match MW4.
    constexpr camo::ModelLayout layout{80, 56, 64};
    std::array<std::byte, 162> memory;
    memory.fill(std::byte{0xa5});
    const camo::MutableBytes models{memory.data() + 1, 160}; // Deliberately unaligned.
    camo::apply_camo(models, 2, layout, 0x1122334455667788ULL);
    for (std::size_t i = 0; i < memory.size(); ++i) {
        std::byte expected{0xa5};
        for (std::size_t model = 0; model < 2; ++model) {
            const auto start = 1 + model * 80;
            if (i >= start + 56 && i < start + 64)
                expected = static_cast<std::byte>((0x1122334455667788ULL >> (8 * (i - start - 56))) & 0xffU);
            if (i == start + 64) expected = std::byte{1};
        }
        check(memory[i] == expected, "Write must preserve all unrelated and guard bytes");
    }
    const auto before = memory;
    rejects([&] { camo::apply_camo(models, 3, layout, 1); }, "Short array rejected");
    check(memory == before, "Invalid count must not partially write");
    rejects([&] { camo::apply_camo(models, std::numeric_limits<std::size_t>::max(), layout, 1); }, "Overflow count rejected");
    rejects([&] { camo::apply_camo(models, 2, {0, 0, 0}, 1); }, "Unconfigured layout rejected");
    rejects([&] { camo::apply_camo(models, 2, {80, 76, 64}, 1); }, "Cross-record pointer rejected");
    rejects([&] { camo::apply_camo(models, 2, {80, 56, 60}, 1); }, "Overlapping fields rejected");
    rejects([&] { camo::apply_camo(models, 2, layout, 0); }, "Null camo rejected");
    rejects([&] { camo::apply_camo({nullptr, 160}, 2, layout, 1); }, "Null model array rejected");
    camo::apply_camo({nullptr, 0}, 0, layout, 1);
    check(memory == before, "Rejected and empty writes must preserve memory");
    camo::request_refresh(models, 159);
    check(memory[160] == std::byte{1} && memory[161] == std::byte{0xa5}, "Refresh field boundary");
    rejects([&] { camo::request_refresh(models, 160); }, "Refresh outside buffer rejected");
    rejects([] { camo::request_refresh({nullptr, 0}, 0); }, "Empty refresh buffer rejected");
}
void cycle_tests() {
    camo::CamoCycle cycle({1, 7, 19});
    check(cycle.current() == 1, "First camo");
    check(cycle.next() == 7 && cycle.next() == 19 && cycle.next() == 1, "Cycle wraps");
    camo::CamoCycle single({42});
    check(single.next() == 42, "Single ID wraps");
    rejects([] { camo::CamoCycle empty({}); }, "Empty cycle rejected");
    rejects([] { camo::CamoCycle negative({-1}); }, "Negative camo ID rejected");
}
}

int main() {
    try {
        pattern_tests();
        override_tests();
        cycle_tests();
        std::cout << "Passed " << checks << " checks (synthetic buffers; no game compatibility claim).\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Failed: " << error.what() << '\n';
        return 1;
    }
}
