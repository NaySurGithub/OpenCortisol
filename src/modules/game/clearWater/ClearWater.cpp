#include "modules/game/clearWater/ClearWater.hpp"

#include "modules/Manager.hpp"

namespace cortisol::client::feature::impl::game {

ClearWater::ClearWater() : Base("game.clear_water", "Clear Water", Category::game) {
    describe("Makes water clear when under water");
}

const Registration<ClearWater> registration;

}
