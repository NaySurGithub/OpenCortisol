#pragma once

#include <string_view>

namespace cortisol::client::command {

// A dot-prefixed line runs locally and is consumed before the chat sender.
bool handle(std::string_view line, void* chat_model);

}
