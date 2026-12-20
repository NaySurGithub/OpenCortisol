#pragma once

#include "engine/sdk/NativeRef.hpp"

#include <cstdint>

namespace cortisol::engine::sdk::ui {

// ClientInstance::openInventory, what the inventory button runs. game thread only
bool open_inventory(LocalPlayer player);

}
