#include "engine/sdk/Offsets.hpp"

#if defined(CORTISOL_BLOCK_HIT)

#include "modules/visual/blockHit/BlockHit.hpp"

#include "modules/Manager.hpp"
#include "platform/config/Profile.hpp"

namespace cortisol::client::feature::impl::visual {

BlockHit::BlockHit() : Base("visual.blockhit", "BlockHit", Category::visual) {
    platform::config::migrate_module_settings("combat.blockhit", id());
    reload(true);
    describe("Shows the classic Java sword guard while you hold Use in first or third person.");
}

const Registration<BlockHit> registration;

}

#endif
