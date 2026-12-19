#pragma once

#include "Files.hpp"

namespace cortisol::launcher::chams {

inline constexpr std::string_view kAbi = "cortisol-chams-v3\n";
inline constexpr std::string_view kReceipt = "cortisol-materials.receipt.json";
inline constexpr std::string_view kJournal = "transaction.json";

bool is_safe_name(std::string_view name);
bool is_owned_name(std::string_view name);

class DirectoryLock {
public:
    explicit DirectoryLock(const std::filesystem::path& directory);
    ~DirectoryLock();
    DirectoryLock(const DirectoryLock&) = delete;
    DirectoryLock& operator=(const DirectoryLock&) = delete;

private:
    files::Handle handle_;
};

class Installation {
public:
    Installation(std::filesystem::path directory, const std::filesystem::path& cache);
    ~Installation();
    Installation(const Installation&) = delete;
    Installation& operator=(const Installation&) = delete;

    void stage(std::string_view name, View data);
    const Json& outputs() const;
    void commit(const Json& previous);
    static void recover(const std::filesystem::path& directory, const std::filesystem::path& transaction);

private:
    Json prepare_journal(const Json& previous) const;
    void publish(const Json& journal) const;

    std::filesystem::path directory_;
    std::filesystem::path transaction_;
    Json outputs_ = Json::object();
    std::vector<std::string> order_;
};

}
