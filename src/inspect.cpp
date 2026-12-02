#include "camo/core.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: camo_inspect flat-image.bin \"AA BB ? CC\" [--call | --i32 offset]\n"
                     "Offline scanner. Input must use mapped-image layout for --call.\n"
                     "This tool does not attach to a game or verify MW4 compatibility.\n";
        return 2;
    }
    try {
        const bool call = argc == 4 && std::string(argv[3]) == "--call";
        const bool displacement = argc == 5 && std::string(argv[3]) == "--i32";
        if (argc != 3 && !call && !displacement) throw std::invalid_argument("Invalid arguments");
        std::ifstream file(argv[1], std::ios::binary);
        if (!file) throw std::runtime_error("Cannot open input file");
        std::vector<char> raw{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        if (file.bad()) throw std::runtime_error("Failed while reading input file");
        std::vector<std::byte> image;
        image.reserve(raw.size());
        for (char byte : raw) image.push_back(static_cast<std::byte>(static_cast<unsigned char>(byte)));
        const camo::Bytes view{image.data(), image.size()};
        const auto offset = camo::find_unique(view, camo::parse_pattern(argv[2]));
        std::cout << "Unique match at image offset 0x" << std::hex << offset << '\n';
        if (call) std::cout << "Call target at image offset 0x" << camo::resolve_e8(view, offset) << '\n';
        if (displacement) {
            const std::string text = argv[4];
            if (text.empty() || text.front() == '-') throw std::invalid_argument("Invalid offset");
            std::size_t consumed = 0;
            const auto relative = std::stoull(text, &consumed, 0);
            if (consumed != text.size() || relative > std::numeric_limits<std::size_t>::max() - offset)
                throw std::invalid_argument("Invalid or overflowing offset");
            const auto value = camo::read_i32_le(view, offset + static_cast<std::size_t>(relative));
            std::cout << "Signed 32-bit displacement: " << std::dec << value << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
