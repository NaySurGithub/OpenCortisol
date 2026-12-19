#include "launcher/chams/Hash.hpp"

#include <windows.h>
#include <bcrypt.h>

namespace cortisol::launcher::chams {

std::array<std::uint8_t, 32> sha256(View binary) {
    std::array<std::uint8_t, 32> result;
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(binary.data()), size32(binary.size()),
                   result.data(), static_cast<ULONG>(result.size())) < 0) {
        throw std::runtime_error("SHA-256 failed");
    }
    return result;
}

}
