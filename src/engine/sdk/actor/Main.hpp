#pragma once

#include "engine/sdk/entity/Context.hpp"

namespace cortisol::engine::sdk::actor {

class Main {
public:
    [[nodiscard]] entity::Context& context() {
        return context_;
    }
    [[nodiscard]] const entity::Context& context() const {
        return context_;
    }

private:
    [[maybe_unused]] void* vtable_ = nullptr;
    entity::Context context_;
};

}
