#include "modules/misc/disabler/Disabler.hpp"

#include "modules/Manager.hpp"

namespace cortisol::client::feature::impl::misc {

Disabler::Disabler() : Base("misc.disabler", "Disabler", Category::misc) {
    describe("Disables anti cheat checks");
    no_respawn_.depends_on(mode_, {0});
    mode_.describe("Lifeboat - Disable lifeboat anti cheat\nSingleplayer - Turns off the singleplayer world's movement "
                   "and fall damage checks\nSentinel - Sends every movement packet as two copies at extreme positions and drops quick teleports of other entities");
    no_respawn_.describe("Keeps the bypass running through death and respawn, and always drops server teleports");
}

std::string Disabler::simple_suffix() const {
    return std::string(mode_.value());
}

const Registration<Disabler> registration;

}
