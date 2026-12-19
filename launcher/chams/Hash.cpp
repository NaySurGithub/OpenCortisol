#include "Hash.hpp"

namespace cortisol::launcher::chams {

std::string hex(View binary) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(binary.size() * 2);
    for (const auto byte : binary) {
        result.push_back(digits[byte >> 4]);
        result.push_back(digits[byte & 15]);
    }
    return result;
}

std::string sha256_hex(View binary) {
    return hex(sha256(binary));
}

std::uint64_t shader_hash(View binary) {
    const auto digest = sha256(binary);
    return Reader(digest).u64();
}

std::uint64_t fingerprint(View binary) {
    std::uint64_t result = 0xcbf29ce484222325;
    for (const auto byte : binary) {
        result = (result ^ byte) * 0x100000001b3;
    }
    return result;
}

std::string fingerprint_hex(View binary) {
    return hex(fingerprint(binary));
}

std::string hex(std::uint64_t value) {
    std::array<std::uint8_t, 8> big_endian;
    for (unsigned i = 0; i < 8; ++i) {
        big_endian[i] = static_cast<std::uint8_t>(value >> ((7 - i) * 8));
    }
    return hex(big_endian);
}
}
