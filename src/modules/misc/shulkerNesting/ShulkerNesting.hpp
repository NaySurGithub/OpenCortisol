#pragma once

#include "modules/Base.hpp"

namespace cortisol::client::feature::impl::misc {

class ShulkerNesting final : public Base {
public:
    ShulkerNesting();
    [[nodiscard]] bool available() const override;
};

}
