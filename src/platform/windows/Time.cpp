#include "platform/Time.hpp"

namespace cortisol::platform::time {

std::tm local(std::time_t stamp) {
    std::tm result{};
    localtime_s(&result, &stamp);
    return result;
}

}
