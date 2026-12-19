#pragma once

#include "launcher/Injector.hpp"

namespace cortisol::launcher::chams {
// The macOS app calls the same helper inside the game's Wine prefix.
injector::Result prepare(const std::filesystem::path& game_directory);
}
