#pragma once

#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace cortisol::launcher::chams {

using Bytes = std::vector<std::uint8_t>;
using View = std::span<const std::uint8_t>;

inline View bytes(std::string_view text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

class Reader {
public:
    explicit Reader(View data) : data_(data) {
    }
    std::size_t position() const {
        return position_;
    }
    std::size_t remaining() const {
        return data_.size() - position_;
    }
    View take(std::size_t count) {
        if (count > remaining()) {
            throw std::runtime_error("truncated material or shader");
        }
        const auto result = data_.subspan(position_, count);
        position_ += count;
        return result;
    }
    template <typename T>
    T integer() {
        const auto raw = take(sizeof(T));
        T result = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            result |= static_cast<T>(raw[i]) << (i * 8);
        }
        return result;
    }
    std::uint8_t u8() {
        return integer<std::uint8_t>();
    }
    std::uint16_t u16() {
        return integer<std::uint16_t>();
    }
    std::uint32_t u32() {
        return integer<std::uint32_t>();
    }
    std::uint64_t u64() {
        return integer<std::uint64_t>();
    }
    bool boolean() {
        const auto value = u8();
        if (value > 1) {
            throw std::runtime_error("invalid material boolean at " + std::to_string(position_ - 1));
        }
        return value != 0;
    }
    View array() {
        return take(u32());
    }
    std::string string() {
        const auto raw = array();
        return {reinterpret_cast<const char*>(raw.data()), raw.size()};
    }
    void finish() const {
        if (remaining()) {
            throw std::runtime_error("unexpected trailing material or shader data");
        }
    }

private:
    View data_;
    std::size_t position_ = 0;
};

inline void append(Bytes& out, View data) {
    out.insert(out.end(), data.begin(), data.end());
}
template <typename T>
void put(Bytes& out, T value) {
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
    }
}
inline std::uint32_t size32(std::size_t size) {
    if (size > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("material exceeds format limit");
    }
    return static_cast<std::uint32_t>(size);
}
inline void array(Bytes& out, View data) {
    put(out, size32(data.size()));
    append(out, data);
}
inline void string(Bytes& out, std::string_view text) {
    array(out, bytes(text));
}
inline Bytes copy(View view) {
    return {view.begin(), view.end()};
}

}
