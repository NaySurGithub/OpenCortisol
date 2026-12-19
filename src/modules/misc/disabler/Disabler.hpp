#pragma once

#include "modules/Base.hpp"
#include "modules/setting/Boolean.hpp"
#include "modules/setting/Mode.hpp"

#include <string>

namespace cortisol::client::feature::impl::misc {

class Disabler final : public Base {
public:
    Disabler();

    [[nodiscard]] std::string simple_suffix() const override;

    [[nodiscard]] bool no_respawn() const {
        return no_respawn_.value();
    }
    [[nodiscard]] bool lifeboat() const {
        return mode_.index() == 0;
    }
    [[nodiscard]] bool singleplayer() const {
        return mode_.index() == 1;
    }
    [[nodiscard]] bool sentinel() const {
        return mode_.index() == 2;
    }

private:
    setting::Mode mode_{*this, "mode", "Mode", {"Lifeboat", "Singleplayer", "Sentinel"}};
    setting::Boolean no_respawn_{*this, "no_respawn", "No respawn", false};
};

}
