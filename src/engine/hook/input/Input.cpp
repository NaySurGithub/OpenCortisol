#include "engine/hook/Manager.hpp"

#include "platform/Input.hpp"

namespace cortisol::engine::hook::impl::input {

const Registration registration{platform::input::start, nullptr, platform::input::stop};

}
