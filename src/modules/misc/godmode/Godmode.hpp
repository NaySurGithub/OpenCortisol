#pragma once

#include "modules/Base.hpp"

namespace cortisol::client::feature::impl::misc {

class Godmode final : public Base {
public:
    Godmode();

    [[nodiscard]] bool available() const override;
};

}
