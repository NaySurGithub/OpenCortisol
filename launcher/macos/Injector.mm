#import <AppKit/AppKit.h>

#include "launcher/Injector.hpp"

#include "platform/macos/Wine.hpp"

#include <libproc.h>
#include <spawn.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cstdio>
#include <string>
#include <vector>

extern char** environ;

namespace cortisol::launcher::injector {
namespace {

namespace wine = platform::macos::wine;

constexpr std::string_view kGameExecutable = "Minecraft.Windows.exe";
constexpr std::string_view kWineRuntime = "Contents/Resources/backend/runtime/wine/bin/wine";

bool ends_with(std::string_view value, std::string_view suffix) {
    return value.size() >= suffix.size() && value.substr(value.size() - suffix.size()) == suffix;
}

std::vector<pid_t> all_processes() {
    std::vector<pid_t> pids(static_cast<std::size_t>(proc_listallpids(nullptr, 0)) + 64);
    const int count = proc_listallpids(pids.data(), static_cast<int>(pids.size() * sizeof(pid_t)));
    pids.resize(count > 0 ? static_cast<std::size_t>(count) : 0);
    return pids;
}

std::string first_argument(pid_t pid) {
    int mib[3] = {CTL_KERN, KERN_PROCARGS2, pid};
    std::size_t size = 0;
    if (sysctl(mib, 3, nullptr, &size, nullptr, 0) != 0 || size <= sizeof(int)) {
        return {};
    }
    std::string buffer(size, '\0');
    if (sysctl(mib, 3, buffer.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    buffer.resize(size);
    std::size_t cursor = buffer.find('\0', sizeof(int));
    cursor = buffer.find_first_not_of('\0', cursor);
    if (cursor == std::string::npos) {
        return {};
    }
    return buffer.substr(cursor, buffer.find('\0', cursor) - cursor);
}

std::optional<pid_t> find_game() {
    for (const pid_t pid : all_processes()) {
        if (pid > 0 && ends_with(first_argument(pid), kGameExecutable)) {
            return pid;
        }
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> find_wine() {
    std::error_code error;
    if (const char* custom = std::getenv("CORTISOL_WINE"); custom != nullptr && *custom != '\0') {
        return std::filesystem::path(custom);
    }

    std::array<char, PROC_PIDPATHINFO_MAXSIZE> path{};
    for (const pid_t pid : all_processes()) {
        if (pid > 0 && proc_pidpath(pid, path.data(), path.size()) > 0 && ends_with(path.data(), "/bin/wineserver")) {
            const auto candidate = std::filesystem::path(path.data()).parent_path() / "wine";
            if (std::filesystem::is_regular_file(candidate, error)) {
                return candidate;
            }
        }
    }

    std::vector<std::filesystem::path> apps;
    @autoreleasepool {
        for (NSString* bundle_id in @[@"dev.bedrockonmacos.launcher", @"dev.bedrockonmacos"]) {
            if (NSURL* url = [NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:bundle_id]) {
                apps.emplace_back(url.fileSystemRepresentation);
            }
        }
    }
    apps.emplace_back("/Applications/Blockintosh.app");
    apps.emplace_back("/Applications/Blockintosh-Beta.app");
    if (const char* home = std::getenv("HOME")) {
        apps.emplace_back(std::filesystem::path(home) / "Applications/Blockintosh.app");
        apps.emplace_back(std::filesystem::path(home) / "Applications/Blockintosh-Beta.app");
    }
    for (const auto& app : apps) {
        const auto candidate = app / kWineRuntime;
        if (std::filesystem::is_regular_file(candidate, error)) {
            return candidate;
        }
    }
    return std::nullopt;
}

std::filesystem::path helper_path() {
    @autoreleasepool {
        return std::filesystem::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation) /
            "CortisolInjector.exe";
    }
}

std::string windows_path(const std::filesystem::path& path) {
    std::error_code error;
    std::string result = "Z:" + std::filesystem::absolute(path, error).string();
    for (auto& c : result) {
        if (c == '/') {
            c = '\\';
        }
    }
    return result;
}

struct Output {
    int code = -1;
    std::string text;
};

std::optional<Output> run_helper(std::string_view command, const std::filesystem::path& dll, std::string& failure) {
    const auto wine_binary = find_wine();
    if (!wine_binary) {
        failure = "blockintosh wine not found, set CORTISOL_WINE";
        return std::nullopt;
    }
    std::error_code error;
    const auto helper = helper_path();
    if (!std::filesystem::is_regular_file(helper, error)) {
        failure = "CortisolInjector.exe missing from the app bundle";
        return std::nullopt;
    }

    const std::string wine_string = wine_binary->string();
    const std::string helper_string = helper.string();
    const std::string command_string(command);
    const std::string dll_string = windows_path(dll);
    std::vector<char*> arguments{const_cast<char*>(wine_string.c_str()), const_cast<char*>(helper_string.c_str()),
                                 const_cast<char*>(command_string.c_str()), const_cast<char*>(dll_string.c_str()),
                                 nullptr};

    std::vector<std::string> owned_environment{"WINEPREFIX=" + wine::prefix().string(), "WINEDEBUG=-all"};
    for (char** entry = environ; *entry != nullptr; ++entry) {
        const std::string_view value(*entry);
        if (!value.starts_with("WINEPREFIX=") && !value.starts_with("WINEDEBUG=")) {
            owned_environment.emplace_back(value);
        }
    }
    std::vector<char*> environment;
    for (auto& entry : owned_environment) {
        environment.push_back(entry.data());
    }
    environment.push_back(nullptr);

    int pipe_ends[2];
    if (pipe(pipe_ends) != 0) {
        failure = "could not create a pipe";
        return std::nullopt;
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, pipe_ends[1], STDOUT_FILENO);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addclose(&actions, pipe_ends[0]);
    posix_spawn_file_actions_addclose(&actions, pipe_ends[1]);

    pid_t child = 0;
    const int spawned =
        posix_spawn(&child, wine_string.c_str(), &actions, nullptr, arguments.data(), environment.data());
    posix_spawn_file_actions_destroy(&actions);
    close(pipe_ends[1]);
    if (spawned != 0) {
        close(pipe_ends[0]);
        failure = "could not start wine (" + std::to_string(spawned) + ")";
        return std::nullopt;
    }

    Output output;
    std::array<char, 512> chunk{};
    for (ssize_t read_size; (read_size = read(pipe_ends[0], chunk.data(), chunk.size())) > 0;) {
        output.text.append(chunk.data(), static_cast<std::size_t>(read_size));
    }
    close(pipe_ends[0]);
    int status = 0;
    waitpid(child, &status, 0);
    output.code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    return output;
}

Result run_action(std::string_view command, const std::filesystem::path& dll) {
    if (!find_game()) {
        return {false, "minecraft is not running"};
    }
    std::string failure;
    const auto output = run_helper(command, dll, failure);
    if (!output) {
        return {false, failure};
    }
    std::string text = output->text;
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    const auto space = text.find(' ');
    std::string message = space == std::string::npos ? text : text.substr(space + 1);
    if (message.empty()) {
        message = "injector exited with " + std::to_string(output->code);
    }
    return {output->code == 0, message};
}

}

Status status(const std::filesystem::path& dll) {
    Status result;
    const auto game = find_game();
    if (!game) {
        return result;
    }
    result.game = static_cast<int>(*game);

    std::string failure;
    if (const auto output = run_helper("status", dll, failure); output && output->code == 0) {
        int windows_pid = 0;
        int loaded = 0;
        if (std::sscanf(output->text.c_str(), "game=%d loaded=%d", &windows_pid, &loaded) == 2) {
            result.loaded = loaded != 0;
        }
    }
    return result;
}

Result inject(const std::filesystem::path& dll) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(dll, error)) {
        return {false, "dll not found"};
    }
    return run_action("inject", dll);
}

Result uninject(const std::filesystem::path& dll) {
    return run_action("uninject", dll);
}

}
