#include "Installation.hpp"

#include "launcher/chams/Hash.hpp"
#include "launcher/chams/Material.hpp"

#include <algorithm>
#include <utility>

namespace cortisol::launcher::chams {
namespace fs = std::filesystem;
namespace {

std::wstring lock_name(const fs::path& directory) {
    const auto path = directory.wstring();
    const View binary{reinterpret_cast<const std::uint8_t*>(path.data()), path.size() * sizeof(wchar_t)};
    return L"Local\\CortisolMaterials-" + fs::path(fingerprint_hex(binary)).wstring();
}

}

DirectoryLock::DirectoryLock(const fs::path& directory)
    : handle_(CreateMutexW(nullptr, FALSE, lock_name(directory).c_str())) {
    if (!handle_.get()) {
        throw std::runtime_error("cannot create material installation lock");
    }
    const auto result = WaitForSingleObject(handle_.get(), 30000);
    if (result != WAIT_OBJECT_0 && result != WAIT_ABANDONED) {
        throw std::runtime_error("material installation is busy");
    }
}

DirectoryLock::~DirectoryLock() {
    ReleaseMutex(handle_.get());
}

bool is_safe_name(std::string_view name) {
    return !name.empty() && name.size() < 200 && name.front() != '.' &&
        std::all_of(
            name.begin(), name.end(),
            [](unsigned char c) {
                return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' ||
                    c == '-' || c == '_';
            });
}

bool is_owned_name(std::string_view name) {
    return is_safe_name(name) &&
        (name.starts_with("Cortisol") || name.starts_with("cortisol-") ||
         (name.starts_with("mask_") && name.ends_with(".dxbc")) || is_actor_material(name));
}

Installation::Installation(fs::path directory, const fs::path& cache)
    : directory_(std::move(directory)), transaction_(cache / "transaction") {
    if (fs::exists(transaction_)) {
        throw std::runtime_error("material transaction was not recovered");
    }
    fs::create_directories(transaction_ / "new");
    fs::create_directories(transaction_ / "old");
}

Installation::~Installation() {
    std::error_code error;
    const bool pending = fs::exists(transaction_ / kJournal, error);
    if (!pending && !error) {
        fs::remove_all(transaction_, error);
    }
}

void Installation::stage(std::string_view name, View data) {
    if (!is_owned_name(name)) {
        throw std::runtime_error("unsafe generated filename");
    }
    const auto digest = sha256_hex(data);
    const auto key = std::string(name);
    if (outputs_.contains(key)) {
        if (outputs_.at(key).get<std::string>() != digest) {
            throw std::runtime_error("conflicting generated shaders");
        }
        return;
    }
    outputs_[key] = digest;
    files::write(transaction_ / "new" / key, data);
    order_.push_back(key);
}

const Json& Installation::outputs() const {
    return outputs_;
}

Json Installation::prepare_journal(const Json& previous) const {
    Json old_outputs = Json::object();
    if (fs::exists(directory_ / kReceipt)) {
        old_outputs = files::read_json(directory_ / kReceipt).at("outputs");
    }
    for (const auto& item : previous.value("materials", Json::array())) {
        const auto name = item.at("patched_name").get<std::string>();
        if (!is_owned_name(name)) {
            throw std::runtime_error("invalid previous material name");
        }
        old_outputs[name] = item.at("patched_sha256");
    }
    Json journal = Json::array();
    for (const auto& name : order_) {
        const auto target = directory_ / name;
        auto temporary = target;
        temporary += L".cortisol-new";
        if (fs::exists(temporary)) {
            throw std::runtime_error("staging file already exists: " + temporary.filename().string());
        }
        if (files::hash(transaction_ / "new" / name) != outputs_.at(name).get<std::string>()) {
            throw std::runtime_error("prepared material changed before publication");
        }
        const bool existed = fs::exists(target);
        const auto before = existed ? files::hash(target) : "";
        const auto after = outputs_.at(name).get<std::string>();
        if (before == after) {
            continue;
        }
        if (existed && name != "cortisol-chams.json" && name != "cortisol-chams.abi" && name != kReceipt &&
            (!old_outputs.contains(name) || old_outputs.at(name).get<std::string>() != before)) {
            throw std::runtime_error("existing file differs; preserve or restore it before retrying: " + name);
        }
        if (existed) {
            files::write(transaction_ / "old" / name, files::read(target));
        }
        journal.push_back({{"name", name}, {"existed", existed}, {"before", before}, {"after", after}});
    }

    return journal;
}

void Installation::publish(const Json& journal) const {
    for (const auto& entry : journal) {
        const auto name = entry.at("name").get<std::string>();
        const auto target = directory_ / name;
        // Detect edits between preparation and publication as well.
        if (entry.at("existed").get<bool>()) {
            if (files::hash(target) != entry.at("before").get<std::string>()) {
                throw std::runtime_error("material changed during install");
            }
        } else if (fs::exists(target)) {
            throw std::runtime_error("material appeared during install");
        }
        files::atomic_write(target, files::read(transaction_ / "new" / name));
    }
    // Publish completion before deleting backups, so interrupted cleanup never triggers a partial rollback.
    files::replace(transaction_ / kJournal, transaction_ / "committed.json");
}

void Installation::commit(const Json& previous) {
    const auto journal = prepare_journal(previous);
    files::atomic_write(transaction_ / kJournal, bytes(files::dump_json(journal)));
    try {
        publish(journal);
    } catch (const std::exception& error) {
        const std::string failure = error.what();
        try {
            recover(directory_, transaction_);
        } catch (const std::exception& rollback) {
            throw std::runtime_error(failure + "; recovery retained: " + rollback.what());
        }
        throw std::runtime_error(failure + "; previous materials restored");
    }
    fs::remove_all(transaction_);
}

void Installation::recover(const fs::path& directory, const fs::path& transaction) {
    const auto journal = transaction / kJournal;
    if (!fs::exists(journal)) {
        return;
    }
    const auto entries = files::read_json(journal);
    if (!entries.is_array()) {
        throw std::runtime_error("invalid material recovery journal");
    }
    // Check the entire rollback before touching a file; never overwrite an outside edit.
    for (const auto& entry : entries) {
        const auto name = entry.at("name").get<std::string>();
        if (!is_owned_name(name)) {
            throw std::runtime_error("unsafe recovery filename");
        }
        const auto target = directory / name;
        if (entry.at("existed").get<bool>() &&
            files::hash(transaction / "old" / name) != entry.at("before").get<std::string>()) {
            throw std::runtime_error("damaged material recovery backup");
        }
        if (fs::exists(target)) {
            const auto digest = files::hash(target);
            if (digest != entry.at("after").get<std::string>() &&
                (!entry.at("existed").get<bool>() || digest != entry.at("before").get<std::string>())) {
                throw std::runtime_error("material changed during interrupted install: " + name);
            }
        }
    }
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        const auto name = it->at("name").get<std::string>();
        const auto target = directory / name;
        auto temporary = target;
        temporary += L".cortisol-new";
        if (fs::exists(temporary)) {
            // A crash can leave a partial write. The journal owns this temporary, never the stock file.
            files::require_regular(temporary);
            fs::remove(temporary);
        }
        if (it->at("existed").get<bool>()) {
            files::atomic_write(target, files::read(transaction / "old" / name));
        } else {
            fs::remove(target);
        }
    }
    files::replace(journal, transaction / "recovered.json");
    fs::remove_all(transaction);
}

}
