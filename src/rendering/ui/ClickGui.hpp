#pragma once

#include "modules/Base.hpp"

#include <imgui.h>

namespace cortisol::rendering::ui {

void init();
void render();
void tick();
// flips a module the way a click in the menu does, toggle alerts included
void toggle_module(client::feature::Base& feature);
}
