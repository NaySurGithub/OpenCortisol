#pragma once

#include <string_view>

namespace cortisol::client::feature {
class TargetFilter;
}

namespace cortisol::engine::hook::targeting {

enum class Kind { unknown, hostile, passive, neutral };

[[nodiscard]] std::string_view bare_type(std::string_view identifier);
[[nodiscard]] Kind classify(std::string_view identifier);
// visual modules still have Animals/Mobs rather than a separate Neutral switch.
[[nodiscard]] Kind visual_kind(std::string_view identifier);
[[nodiscard]] std::string_view rejection(Kind kind, const client::feature::TargetFilter& filter);

}
