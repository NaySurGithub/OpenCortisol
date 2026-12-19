#include "engine/sdk/ui/Screen.hpp"

#include "engine/abi/Call.hpp"
#include "engine/memory/Image.hpp"
#include "engine/sdk/Layout.hpp"
#include "engine/sdk/Offsets.hpp"
#include "engine/sdk/entity/Lookup.hpp"

namespace cortisol::engine::sdk::ui {

bool open_inventory(std::uintptr_t player) {
    using OpenInventory = void(CORTISOL_GAME_CALL*)(std::uintptr_t, bool);
    auto* open = reinterpret_cast<OpenInventory>(memory::resolve<void>(offsets::ClientInstance::OpenInventory));
    std::uintptr_t client = 0;
    if (open == nullptr || player == 0 ||
        !entity::read_bytes(player + layout::Block::LocalPlayerClient, &client, sizeof(client)) || client == 0) {
        return false;
    }
    open(client, false);
    return true;
}

}
