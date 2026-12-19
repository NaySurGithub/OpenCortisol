#include "modules/game/weather/Weather.hpp"

#include "modules/Manager.hpp"

namespace cortisol::client::feature::impl::game {

Weather::Weather() : Base("game.weather", "Weather", Category::game) {
    describe("Change the weather");
    weather_.describe("Weather to show");
}

const Registration<Weather> registration;

}
