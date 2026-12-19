#pragma once

#include "launcher/chams/Bytes.hpp"

#include <windows.h>
#include <nlohmann/json.hpp>

#include <filesystem>

namespace cortisol::launcher::chams {

using Json = nlohmann::ordered_json;

namespace files {

class Handle {
public:
    explicit Handle(HANDLE value) : value_(value) {
    }
    ~Handle();
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    HANDLE get() const;

private:
    HANDLE value_;
};

void require_regular(const std::filesystem::path& path);
Bytes read(const std::filesystem::path& path);
void write(const std::filesystem::path& path, View data);
void replace(const std::filesystem::path& source, const std::filesystem::path& destination);
void atomic_write(const std::filesystem::path& path, View data);
Json read_json(const std::filesystem::path& path);
std::string dump_json(const Json& value);
std::string hash(const std::filesystem::path& path);

}
}
