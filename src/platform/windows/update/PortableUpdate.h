#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace HuhuCapture::Platform::PortableUpdate {
namespace fs = std::filesystem;

inline constexpr wchar_t workspaceName[] = L".huhucapture-update";
inline constexpr wchar_t executableName[] = L"huhucapture.exe";
inline constexpr wchar_t assistantName[] = L"huhucapture-update.exe";
inline constexpr wchar_t recoveryName[] = L"recover.exe";
inline constexpr wchar_t oldInventoryName[] = L"old.inventory";
inline constexpr wchar_t newInventoryName[] = L"new.inventory";
inline constexpr wchar_t pendingName[] = L"pending";
inline constexpr wchar_t committedName[] = L"committed";
inline constexpr wchar_t revertedName[] = L"reverted";
inline constexpr wchar_t lockName[] = L"lock";
inline constexpr wchar_t configurationName[] = L"configuration";
inline constexpr wchar_t targetVersionName[] = L"target-version";

class Handle {
public:
    explicit Handle(HANDLE value = INVALID_HANDLE_VALUE) noexcept : value_(value) {}
    Handle(Handle&& other) noexcept;
    Handle& operator=(Handle&& other) noexcept;
    ~Handle();
    explicit operator bool() const noexcept;
    HANDLE get() const noexcept { return value_; }
private:
    HANDLE value_;
};

struct File {
    std::uint64_t bytes{};
    std::string sha256;
    bool operator==(const File&) const = default;
};
struct PathOrder {
    bool operator()(const std::wstring& left, const std::wstring& right) const;
};
using Inventory = std::map<std::wstring, File, PathOrder>;
inline constexpr std::uint64_t inventoryLimit = 8 * 1024 * 1024;
inline constexpr std::uint64_t fileLimit = 128 * 1024 * 1024;
inline constexpr std::uint64_t expandedLimit = 2ULL * 1024 * 1024 * 1024;

// A local NTFS path with every directory pinned against rename/reparse changes
// for the lifetime of this object. It is also used for managed subdirectories.
using Directory = std::vector<Handle>;
Directory pinDirectory(const fs::path& path, bool create = false, bool* complete = nullptr);
Handle openFile(const fs::path& path, DWORD access = GENERIC_READ, DWORD share = FILE_SHARE_READ);
bool pathExists(const fs::path& path);
File describe(HANDLE file);
std::string read(const fs::path& path, std::uint64_t limit);
void writeNew(const fs::path& path, std::string_view bytes);
void removeFile(const fs::path& path);
void moveKnown(const fs::path& source, const fs::path& target, const File& expected);
void createWorkspace(const fs::path& path);
void checkWorkspace(const fs::path& path);
std::wstring wide(std::string_view bytes);
std::string utf8(std::wstring_view value);
fs::path modulePath();

bool managedPath(const std::wstring& value);
Inventory parseInventory(std::string_view bytes);
std::string serializeInventory(const Inventory& inventory);
fs::path numberedFile(const fs::path& workspace, bool backup, std::size_t index);

struct Change {
    std::wstring path;
    const File* oldFile{};
    const File* newFile{};
};
std::vector<Change> changes(const Inventory& oldFiles, const Inventory& newFiles);
void validatePlan(const fs::path& root, const fs::path& workspace, std::span<const Change> plan);
void apply(const fs::path& root, const fs::path& workspace, std::span<const Change> plan);
void revert(const fs::path& root, const fs::path& workspace, std::span<const Change> plan);
void cleanWorkspace(const fs::path& workspace, bool keepRecovery = false);
std::wstring quote(std::wstring_view value);
Handle launch(const fs::path& program, std::wstring arguments, std::span<const HANDLE> handles = {});

} // namespace HuhuCapture::Platform::PortableUpdate
