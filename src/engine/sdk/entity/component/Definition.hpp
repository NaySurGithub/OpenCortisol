#pragma once

#include "engine/sdk/Offsets.hpp"

#include <cstddef>
#include <cstring>
#include <string_view>

namespace cortisol::engine::sdk::entity::component {

struct Definition {
    std::byte padding[offsets::ActorDefinition::CanonicalName];
    std::byte canonical_name[0x18];
    std::byte tail[0x28];

    std::string_view name() const {
        const auto size = std::to_integer<unsigned char>(canonical_name[0x17]);
        if ((size & 0x80) == 0) {
            return {
                reinterpret_cast<const char*>(canonical_name),
                static_cast<std::size_t>(size & 0x7F),
            };
        }

        const char* data = nullptr;
        std::size_t length = 0;
        std::memcpy(&data, canonical_name, sizeof(data));
        std::memcpy(&length, canonical_name + sizeof(data), sizeof(length));
        return data == nullptr ? std::string_view{} : std::string_view{data, length};
    }
};

static_assert(sizeof(Definition) == offsets::ComponentSize::ActorDefinition);

}
