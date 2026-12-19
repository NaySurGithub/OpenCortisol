#pragma once

#include <ctime>

namespace cortisol::platform::time {

[[nodiscard]] std::tm local(std::time_t stamp);

}
