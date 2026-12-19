#pragma once

#include "engine/sdk/Offsets.hpp"
#include "engine/sdk/entity/Identifier.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace cortisol::engine::sdk::entity {

class Storage {
public:
    [[nodiscard]] std::span<const Identifier> entities() const {
        return {packed_begin_, packed_end_};
    }

    [[nodiscard]] std::size_t dense_index(Identifier entity) const {
        constexpr auto missing = static_cast<std::size_t>(-1);
        const auto page_index = entity.index() / 2048;
        if (sparse_pages_begin_ == nullptr || sparse_pages_begin_ + page_index >= sparse_pages_end_) {
            return missing;
        }

        const auto* page = sparse_pages_begin_[page_index];
        if (page == nullptr) {
            return missing;
        }

        const Identifier packed_index{page[entity.index() % 2048]};
        const auto dense = packed_index.index();
        const auto packed = entities();
        if (!packed_index.valid() || dense >= packed.size() || packed[dense] != entity) {
            return missing;
        }
        return dense;
    }

    template <typename Component>
    [[nodiscard]] Component* at(std::size_t dense) const {
        constexpr std::size_t page_size = 128;
        if (component_pages_begin_ == nullptr || component_pages_begin_ + dense / page_size >= component_pages_end_) {
            return nullptr;
        }

        auto* page = component_pages_begin_[dense / page_size];
        if (page == nullptr) {
            return nullptr;
        }
        return reinterpret_cast<Component*>(page + sizeof(Component) * (dense % page_size));
    }

    template <typename Component>
    [[nodiscard]] Component* get(Identifier entity) const {
        const auto dense = dense_index(entity);
        return dense == static_cast<std::size_t>(-1) ? nullptr : at<Component>(dense);
    }

private:
    [[maybe_unused]] std::byte padding_00_[0x8];
    std::uint32_t** sparse_pages_begin_;
    std::uint32_t** sparse_pages_end_;
    [[maybe_unused]] std::byte padding_18_[0x8];
    Identifier* packed_begin_;
    Identifier* packed_end_;
    [[maybe_unused]] Identifier* packed_capacity_;
    [[maybe_unused]] std::byte padding_38_[0x18];
    std::byte** component_pages_begin_;
    std::byte** component_pages_end_;
};

class Registry {
public:
    static constexpr std::uint32_t actor_owner_hash = offsets::ComponentHash::ActorOwner;
    static constexpr std::uint32_t state_vector_hash = offsets::ComponentHash::StateVector;
    static constexpr std::uint32_t actor_definition_hash = offsets::ComponentHash::ActorDefinition;

    [[nodiscard]] Storage* storage(std::uint32_t hash) const {
        if (buckets_begin_ == nullptr || buckets_end_ <= buckets_begin_ || nodes_ == nullptr) {
            return nullptr;
        }

        const auto bucket_count = static_cast<std::size_t>(buckets_end_ - buckets_begin_);
        auto node_index = buckets_begin_[(bucket_count - 1) & hash];
        while (node_index != static_cast<std::size_t>(-1)) {
            const auto* node =
                reinterpret_cast<const Node*>(reinterpret_cast<const std::byte*>(nodes_) + node_index * sizeof(Node));
            if (node == sentinel_) {
                return nullptr;
            }
            if (node->hash == hash) {
                return node->storage;
            }
            node_index = node->next;
        }
        return nullptr;
    }

private:
    struct Node {
        std::size_t next;
        std::uint32_t hash;
        std::uint32_t padding;
        Storage* storage;
        std::uint64_t tail;
    };

    [[maybe_unused]] std::byte padding_00_[0x38];
    std::size_t* buckets_begin_;
    std::size_t* buckets_end_;
    [[maybe_unused]] std::byte padding_48_[0x8];
    Node* nodes_;
    Node* sentinel_;
};

}
