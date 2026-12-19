#include "modules/movement/omniSprint/OmniSprint.hpp"

#include "modules/Manager.hpp"

namespace cortisol::client::feature::impl::movement {

OmniSprint::OmniSprint() : Base("movement.omnisprint", "OmniSprint", Category::movement) {
    describe("Lets you sprint in every direction, not only forward");
}

const Registration<OmniSprint> registration;

}
