#include "Files.hpp"

#include "launcher/chams/Hash.hpp"

#include <fstream>

namespace cortisol::launcher::chams::files {
namespace fs = std::filesystem;

Handle::~Handle() {
    if (value_ != nullptr && value_ != INVALID_HANDLE_VALUE) {
        CloseHandle(value_);
    }
}

HANDLE Handle::get() const {
    return value_;
}

void require_regular(const fs::path& path) {
    if (!fs::is_regular_file(fs::symlink_status(path))) {
        throw std::runtime_error("expected regular file: " + path.filename().string());
    }
}

Bytes read(const fs::path& path) {
    require_regular(path);
    const auto size = fs::file_size(path);
    if (size > 256 * 1024 * 1024) {
        throw std::runtime_error("material file exceeds size limit");
    }
    Bytes result(static_cast<std::size_t>(size));
    std::ifstream file(path, std::ios::binary);
    if (!file.read(reinterpret_cast<char*>(result.data()), static_cast<std::streamsize>(result.size()))) {
        throw std::runtime_error("could not read " + path.filename().string());
    }
    return result;
}

void write(const fs::path& path, View data) {
    Handle file(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    DWORD written = 0;
    if (file.get() == INVALID_HANDLE_VALUE ||
        !WriteFile(file.get(), data.data(), size32(data.size()), &written, nullptr) || written != data.size() ||
        !FlushFileBuffers(file.get())) {
        throw std::runtime_error("could not write " + path.filename().string());
    }
}

void replace(const fs::path& source, const fs::path& destination) {
    if (!MoveFileExW(source.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        throw std::runtime_error("could not replace " + destination.filename().string() + " (" +
                                 std::to_string(GetLastError()) + ")");
    }
}

void atomic_write(const fs::path& path, View data) {
    auto temporary = path;
    temporary += L".cortisol-new";
    if (fs::exists(temporary)) {
        throw std::runtime_error("staging file already exists: " + temporary.filename().string());
    }
    try {
        write(temporary, data);
        replace(temporary, path);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        throw;
    }
}

Json read_json(const fs::path& path) {
    const auto binary = read(path);
    if (binary.size() > 4 * 1024 * 1024) {
        throw std::runtime_error("material manifest exceeds size limit");
    }
    return Json::parse(binary.begin(), binary.end());
}

std::string dump_json(const Json& value) {
    return value.dump(2) + "\n";
}

std::string hash(const fs::path& path) {
    return sha256_hex(read(path));
}

}
