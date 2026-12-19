#pragma once

#include "modules/Base.hpp"

#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace cortisol::client::feature {

// a per-type address, unique and stable, that stands in for RTTI's type identity
template <typename T>
[[nodiscard]] const void* feature_type_tag() {
    static const char marker = 0;
    return &marker;
}

class Manager {
public:
    using Factory = std::unique_ptr<Base> (*)();

    static Manager& instance();
    static void add_factory(Factory factory);

    void init();
    void render();
    void unload();

    [[nodiscard]] std::span<const std::unique_ptr<Base>> features() const;

    template <typename T>
    [[nodiscard]] T* find() const {
        static_assert(std::is_base_of_v<Base, T>);
        static T* cached = nullptr;
        if (cached == nullptr) {
            for (const auto& feature : features_) {
                if (feature->type_tag() == feature_type_tag<T>()) {
                    cached = static_cast<T*>(feature.get());
                    break;
                }
            }
        }
        return cached;
    }

    // the feature, or nullptr when it's missing or switched off
    template <typename T>
    [[nodiscard]] T* enabled() const {
        T* feature = find<T>();
        return feature != nullptr && feature->is_enabled() ? feature : nullptr;
    }

private:
    Manager() = default;

    std::vector<std::unique_ptr<Base>> features_;
    bool initialized_ = false;
};

template <typename T>
struct Registration {
    static_assert(std::is_base_of_v<Base, T>);

    Registration() {
        Manager::add_factory([]() -> std::unique_ptr<Base> {
            auto feature = std::make_unique<T>();
            feature->set_type_tag(feature_type_tag<T>());
            return feature;
        });
    }
};

}
