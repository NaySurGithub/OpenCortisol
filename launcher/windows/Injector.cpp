#include "launcher/Injector.hpp"
#include "launcher/chams/Patch.hpp"

#include "platform/windows/Unload.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cwctype>
#include <optional>
#include <string_view>

namespace cortisol::launcher::injector {
namespace {

constexpr wchar_t kGameExecutable[] = L"Minecraft.Windows.exe";

std::wstring lower(std::wstring value) {
    for (auto& c : value) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return value;
}

struct Handle {
    HANDLE value = nullptr;
    ~Handle() {
        if (value != nullptr && value != INVALID_HANDLE_VALUE) {
            CloseHandle(value);
        }
    }
};

std::optional<DWORD> find_game() {
    Handle snapshot{CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)};
    if (snapshot.value == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }
    PROCESSENTRY32W entry{sizeof(entry)};
    for (BOOL ok = Process32FirstW(snapshot.value, &entry); ok; ok = Process32NextW(snapshot.value, &entry)) {
        if (_wcsicmp(entry.szExeFile, kGameExecutable) == 0) {
            return entry.th32ProcessID;
        }
    }
    return std::nullopt;
}

std::optional<MODULEENTRY32W> find_module(DWORD process_id, const std::wstring& module_name) {
    Handle snapshot{CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, process_id)};
    if (snapshot.value == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }
    const std::wstring wanted = lower(module_name);
    MODULEENTRY32W entry{sizeof(entry)};
    for (BOOL ok = Module32FirstW(snapshot.value, &entry); ok; ok = Module32NextW(snapshot.value, &entry)) {
        if (lower(entry.szModule) == wanted) {
            return entry;
        }
    }
    return std::nullopt;
}

bool is_loaded(DWORD process_id, const std::wstring& module_name) {
    return find_module(process_id, module_name).has_value();
}

template <typename T>
bool read_remote(HANDLE process, const std::uint8_t* address, T& out) {
    SIZE_T read = 0;
    return ReadProcessMemory(process, address, &out, sizeof(out), &read) && read == sizeof(out);
}

std::uintptr_t remote_export(HANDLE process, const std::uint8_t* base, std::string_view name) {
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!read_remote(process, base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        !read_remote(process, base + dos.e_lfanew, nt) || nt.Signature != IMAGE_NT_SIGNATURE) {
        return 0;
    }
    const auto& directory = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    IMAGE_EXPORT_DIRECTORY exports{};
    if (directory.VirtualAddress == 0 || !read_remote(process, base + directory.VirtualAddress, exports)) {
        return 0;
    }
    for (DWORD index = 0; index < exports.NumberOfNames; ++index) {
        DWORD name_rva = 0;
        WORD ordinal = 0;
        DWORD function_rva = 0;
        char buffer[64]{};
        SIZE_T read = 0;
        if (!read_remote(process, base + exports.AddressOfNames + index * sizeof(DWORD), name_rva) ||
            !ReadProcessMemory(process, base + name_rva, buffer, sizeof(buffer) - 1, &read)) {
            continue;
        }
        if (name != buffer) {
            continue;
        }
        if (read_remote(process, base + exports.AddressOfNameOrdinals + index * sizeof(WORD), ordinal) &&
            read_remote(process, base + exports.AddressOfFunctions + ordinal * sizeof(DWORD), function_rva)) {
            return function_rva;
        }
    }
    return 0;
}

// LoadLibraryW in the game, started as a remote thread on the dll's full path
Result load_library(DWORD process_id, const std::filesystem::path& dll) {
    std::error_code error;
    const std::wstring path = std::filesystem::absolute(dll, error).wstring();
    if (error || !std::filesystem::is_regular_file(dll, error)) {
        return {false, "Cortisol.dll not found"};
    }
    Handle process{OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
                                   PROCESS_VM_WRITE | PROCESS_VM_READ,
                               FALSE, process_id)};
    if (process.value == nullptr) {
        return {false, "could not open minecraft (" + std::to_string(GetLastError()) + ")"};
    }
    const SIZE_T bytes = (path.size() + 1) * sizeof(wchar_t);
    void* remote = VirtualAllocEx(process.value, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (remote == nullptr) {
        return {false, "could not allocate in minecraft"};
    }
    Result result{false, "could not start the load thread"};
    if (WriteProcessMemory(process.value, remote, path.c_str(), bytes, nullptr)) {
        // kernel32 sits at the same address in every process of a session
        auto* routine = reinterpret_cast<LPTHREAD_START_ROUTINE>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
        Handle thread{CreateRemoteThread(process.value, nullptr, 0, routine, remote, 0, nullptr)};
        if (thread.value != nullptr) {
            WaitForSingleObject(thread.value, 15000);
            DWORD module = 0;
            GetExitCodeThread(thread.value, &module);
            result = module != 0 ? Result{true, "injected"} : Result{false, "LoadLibrary failed in minecraft"};
        }
    }
    VirtualFreeEx(process.value, remote, 0, MEM_RELEASE);
    return result;
}

Result uninject_from(DWORD process_id, const std::wstring& module_name) {
    const auto module = find_module(process_id, module_name);
    if (!module) {
        return {false, "cortisol is not injected"};
    }

    Handle process{OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
                                   PROCESS_VM_WRITE | PROCESS_VM_READ,
                               FALSE, process_id)};
    if (process.value == nullptr) {
        return {false, "could not open minecraft (" + std::to_string(GetLastError()) + ")"};
    }
    const std::uintptr_t offset = remote_export(process.value, module->modBaseAddr, platform::windows::unload_export);
    if (offset == 0) {
        return {false, "this cortisol build cannot unload"};
    }
    auto* routine = reinterpret_cast<LPTHREAD_START_ROUTINE>(module->modBaseAddr + offset);
    Handle thread{CreateRemoteThread(process.value, nullptr, 0, routine, nullptr, 0, nullptr)};
    if (thread.value == nullptr) {
        return {false, "could not start the unload thread"};
    }
    WaitForSingleObject(thread.value, 5000);

    // shutdown joins worker threads and waits on the overlay fence; under wine that has taken longer than 5s
    for (int attempt = 0; attempt < 150; ++attempt) {
        if (!is_loaded(process_id, module_name)) {
            return {true, "uninjected"};
        }
        Sleep(100);
    }
    return {false, "cortisol did not unload in time"};
}
}

Status status(const std::filesystem::path& dll) {
    Status result;
    if (const auto game = find_game()) {
        result.game = static_cast<int>(*game);
        result.loaded = is_loaded(*game, L"Cortisol.dll") || is_loaded(*game, dll.filename().wstring());
    }
    return result;
}

Result inject(const std::filesystem::path& dll) {
    const auto game = find_game();
    if (!game) {
        return {false, "minecraft is not running"};
    }
    if (is_loaded(*game, L"Cortisol.dll") || is_loaded(*game, dll.filename().wstring())) {
        return {false, "already injected"};
    }
    const auto executable = find_module(*game, kGameExecutable);
    if (!executable) {
        return {false, "could not locate the running minecraft installation"};
    }
    const auto materials = chams::prepare(std::filesystem::path(executable->szExePath).parent_path());
    if (!materials.ok) {
        return materials;
    }
    return load_library(*game, dll);
}

Result uninject(const std::filesystem::path& dll) {
    const auto game = find_game();
    if (!game) {
        return {false, "minecraft is not running"};
    }
    return uninject_from(*game, is_loaded(*game, L"Cortisol.dll") ? L"Cortisol.dll" : dll.filename().wstring());
}

}
