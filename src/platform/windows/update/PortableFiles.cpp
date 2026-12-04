#include "platform/windows/update/PortableUpdate.h"
#include "platform/PrivateStorage.h"

#include <bcrypt.h>
#include <sddl.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace HuhuCapture::Platform::PortableUpdate {
namespace {
[[noreturn]] void fail(const char* operation, DWORD error = GetLastError())
{
    throw std::system_error(static_cast<int>(error), std::system_category(), operation);
}

bool ordinary(HANDLE handle, bool directory)
{
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(handle, &info)) fail("Inspect update file");
    return GetFileType(handle) == FILE_TYPE_DISK &&
        !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == directory &&
        (directory || info.nNumberOfLinks == 1);
}

bool missing(DWORD error)
{
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

std::uint64_t size(HANDLE file)
{
    LARGE_INTEGER length{};
    if (!GetFileSizeEx(file, &length)) fail("Read update file size");
    return static_cast<std::uint64_t>(length.QuadPart);
}

bool sameName(std::wstring_view left, std::wstring_view right)
{
    return CompareStringOrdinal(left.data(), static_cast<int>(left.size()),
        right.data(), static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
}

bool partAllowed(std::wstring_view part)
{
    if (part.empty() || part.size() > 255 || part.front() == L' ' || part.back() == L'.' || part.back() == L' ') return false;
    for (const auto character : part) {
        if (character < 32 || character == 127 ||
            std::wstring_view(L"<>:\"/\\|?*~").find(character) != std::wstring_view::npos) return false;
    }
    auto base = part.substr(0, part.find(L'.'));
    while (!base.empty() && base.back() == L' ') base.remove_suffix(1);
    for (const auto device : {L"CON", L"PRN", L"AUX", L"NUL", L"CONIN$", L"CONOUT$"})
        if (sameName(base, device)) return false;
    if (base.size() == 4 && (sameName(base.substr(0, 3), L"COM") || sameName(base.substr(0, 3), L"LPT")))
        return std::wstring_view(L"0123456789\u00b9\u00b2\u00b3").find(base.back()) == std::wstring_view::npos;
    return true;
}

struct LocalAllocation {
    HLOCAL value{};
    ~LocalAllocation() { LocalFree(value); }
};

void renameHandle(HANDLE file, const fs::path& destination)
{
    const auto& name = destination.native();
    const auto nameBytes = name.size() * sizeof(wchar_t);
    const auto length = offsetof(FILE_RENAME_INFO, FileName) + nameBytes + sizeof(wchar_t);
    auto storage = std::make_unique<std::byte[]>(length);
    auto* rename = reinterpret_cast<FILE_RENAME_INFO*>(storage.get());
    rename->FileNameLength = static_cast<DWORD>(nameBytes);
    std::memcpy(rename->FileName, name.c_str(), nameBytes + sizeof(wchar_t));
    if (!SetFileInformationByHandle(file, FileRenameInfo, rename, static_cast<DWORD>(length)))
        fail("Rename verified update file");
}

} // namespace

Handle::Handle(Handle&& other) noexcept : value_(std::exchange(other.value_, INVALID_HANDLE_VALUE)) {}
Handle& Handle::operator=(Handle&& other) noexcept
{
    if (this != &other) {
        if (*this) CloseHandle(value_);
        value_ = std::exchange(other.value_, INVALID_HANDLE_VALUE);
    }
    return *this;
}
Handle::~Handle() { if (*this) CloseHandle(value_); }
Handle::operator bool() const noexcept { return value_ && value_ != INVALID_HANDLE_VALUE; }

bool PathOrder::operator()(const std::wstring& left, const std::wstring& right) const
{
    return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
}

Directory pinDirectory(const fs::path& path, bool create, bool* complete)
{
    const auto drive = path.root_path();
    const auto& name = drive.native();
    if (!path.is_absolute() || name.size() != 3 || name[1] != L':' ||
        path.native().size() >= MAX_PATH)
        throw std::runtime_error("Portable updates require a local drive and a Windows path shorter than MAX_PATH");
    const auto driveType = GetDriveTypeW(drive.c_str());
    wchar_t filesystem[MAX_PATH]{};
    if ((driveType != DRIVE_FIXED && driveType != DRIVE_REMOVABLE) ||
        !GetVolumeInformationW(drive.c_str(), nullptr, 0, nullptr, nullptr, nullptr, filesystem, MAX_PATH) ||
        !sameName(filesystem, L"NTFS"))
        throw std::runtime_error("Portable updates require a local NTFS volume");

    if (complete) *complete = false;
    Directory pins;
    auto current = drive;
    for (const auto& component : path.relative_path()) {
        if (!partAllowed(component.native())) throw std::runtime_error("Invalid portable update directory");
        current /= component;
        const auto open = [&] {
            return Handle(CreateFileW(current.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        };
        auto directory = open();
        if (!directory && create && missing(GetLastError())) {
            if (!CreateDirectoryW(current.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                fail("Create managed update directory");
            directory = open();
        }
        if (!directory) {
            if (complete && missing(GetLastError())) return pins;
            fail("Open managed update directory");
        }
        if (!ordinary(directory.get(), true))
            throw std::runtime_error("Update directory uses a reparse point or aliases a file");
        pins.push_back(std::move(directory));
    }
    if (complete) *complete = true;
    return pins;
}

Handle openFile(const fs::path& path, DWORD access, DWORD share)
{
    if (path.native().size() >= MAX_PATH) throw std::runtime_error("Managed update path is too long");
    Handle file(CreateFileW(path.c_str(), access, share, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr));
    if (!file) fail("Open managed update file");
    if (!ordinary(file.get(), false))
        throw std::runtime_error("Managed update file is linked or is not a regular file");
    return file;
}

bool pathExists(const fs::path& path)
{
    if (path.native().size() >= MAX_PATH) throw std::runtime_error("Managed update path is too long");
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    if (!missing(GetLastError())) fail("Inspect update path");
    return false;
}

File describe(HANDLE file)
{
    File result{size(file), {}};
    if (result.bytes > fileLimit) throw std::runtime_error("A managed update file exceeds the size limit");
    struct Hash {
        BCRYPT_ALG_HANDLE algorithm{};
        BCRYPT_HASH_HANDLE handle{};
        ~Hash() {
            if (handle) BCryptDestroyHash(handle);
            if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
        }
    } hash;
    if (BCryptOpenAlgorithmProvider(&hash.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0 ||
        BCryptCreateHash(hash.algorithm, &hash.handle, nullptr, 0, nullptr, 0, 0) < 0)
        throw std::runtime_error("Initialize update SHA-256");
    LARGE_INTEGER start{};
    if (!SetFilePointerEx(file, start, nullptr, FILE_BEGIN)) fail("Rewind update file");
    std::array<unsigned char, 64 * 1024> buffer{};
    for (auto remaining = result.bytes; remaining;) {
        DWORD count{};
        const auto chunk = static_cast<DWORD>((std::min)(remaining, std::uint64_t(buffer.size())));
        if (!ReadFile(file, buffer.data(), chunk, &count, nullptr) || count != chunk)
            throw std::runtime_error("Read complete managed update file");
        if (BCryptHashData(hash.handle, buffer.data(), count, 0) < 0)
            throw std::runtime_error("Hash managed update file");
        remaining -= count;
    }
    std::array<unsigned char, 32> digest{};
    if (BCryptFinishHash(hash.handle, digest.data(), static_cast<ULONG>(digest.size()), 0) < 0)
        throw std::runtime_error("Finish update SHA-256");
    for (const auto byte : digest) {
        result.sha256 += "0123456789abcdef"[byte >> 4];
        result.sha256 += "0123456789abcdef"[byte & 15];
    }
    return result;
}

std::string read(const fs::path& path, std::uint64_t limit)
{
    auto file = openFile(path);
    const auto length = size(file.get());
    if (length > limit) throw std::runtime_error("Update record exceeds the size limit");
    std::string bytes(static_cast<std::size_t>(length), '\0');
    DWORD count{};
    if (!ReadFile(file.get(), bytes.data(), static_cast<DWORD>(length), &count, nullptr) || count != length)
        throw std::runtime_error("Read complete update record");
    return bytes;
}

void writeNew(const fs::path& path, std::string_view bytes)
{
    if (path.native().size() >= MAX_PATH || bytes.size() > fileLimit)
        throw std::runtime_error("Update output exceeds path or size limits");
    Handle file(CreateFileW(path.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!file) fail("Create exclusive update file");
    DWORD count{};
    if (WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) &&
        count == bytes.size() && FlushFileBuffers(file.get())) return;
    const auto error = GetLastError();
    FILE_DISPOSITION_INFO erase{TRUE};
    SetFileInformationByHandle(file.get(), FileDispositionInfo, &erase, sizeof(erase));
    fail("Write and flush update file", error);
}

void removeFile(const fs::path& path)
{
    if (!pathExists(path)) return;
    auto file = openFile(path, DELETE);
    FILE_DISPOSITION_INFO erase{TRUE};
    if (!SetFileInformationByHandle(file.get(), FileDispositionInfo, &erase, sizeof(erase)))
        fail("Remove owned staging file");
}

void moveKnown(const fs::path& source, const fs::path& target, const File& expected)
{
    const auto sourcePins = pinDirectory(source.parent_path());
    const auto targetPins = pinDirectory(target.parent_path(), true);
    if (target.native().size() >= MAX_PATH) throw std::runtime_error("Managed update path is too long");
    auto file = openFile(source, GENERIC_READ | DELETE);
    if (describe(file.get()) != expected) throw std::runtime_error("Update file differs from its inventory");
    renameHandle(file.get(), target);
}

void createWorkspace(const fs::path& path)
{
    Handle token;
    HANDLE raw{};
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw)) fail("Read updater user");
    token = Handle(raw);
    DWORD length{};
    GetTokenInformation(token.get(), TokenUser, nullptr, 0, &length);
    if (!length || length > 65536) fail("Read updater user size");
    auto user = std::make_unique<std::byte[]>(length);
    if (!GetTokenInformation(token.get(), TokenUser, user.get(), length, &length)) fail("Read updater user SID");
    LPWSTR sid{};
    if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(user.get())->User.Sid, &sid))
        fail("Format updater user SID");
    const LocalAllocation sidMemory{sid};
    const auto rules = std::wstring(L"O:") + sid + L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;" + sid + L")";
    PSECURITY_DESCRIPTOR descriptor{};
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(rules.c_str(), SDDL_REVISION_1, &descriptor, nullptr))
        fail("Create private updater permissions");
    const LocalAllocation descriptorMemory{descriptor};
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), descriptor, FALSE};
    if (!CreateDirectoryW(path.c_str(), &security)) {
        const auto error = GetLastError();
        // A competing preparation may have created the directory. Callers
        // pin and verify its DACL before creating or opening the lock.
        if (error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS)
            fail("Create private update workspace", error);
    }
}

void checkWorkspace(const fs::path& path)
{
    std::error_code error;
    if (!isPrivateStorage(path, true, error))
        throw std::system_error(error, "Verify private update workspace");
}

std::wstring wide(std::string_view bytes)
{
    if (bytes.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
        static_cast<int>(bytes.size()), nullptr, 0);
    if (!length) fail("Decode update record");
    std::wstring text(length, L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
        static_cast<int>(bytes.size()), text.data(), length) != length) fail("Decode update record");
    return text;
}

std::string utf8(std::wstring_view value)
{
    if (value.empty()) return {};
    const int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
        static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (!length) fail("Encode update record");
    std::string bytes(length, '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
        bytes.data(), length, nullptr, nullptr) != length) fail("Encode update record");
    return bytes;
}

fs::path modulePath()
{
    std::array<wchar_t, MAX_PATH> module{};
    const auto length = GetModuleFileNameW(nullptr, module.data(), MAX_PATH);
    if (!length || length >= MAX_PATH) fail("Find running updater executable");
    return fs::path(module.data());
}

bool managedPath(const std::wstring& value)
{
    if (value.empty() || value.size() >= MAX_PATH) return false;
    const std::wstring_view name(value);
    for (std::size_t start = 0;;) {
        const auto end = name.find(L'/', start);
        if (!partAllowed(name.substr(start, end - start))) return false;
        if (end == std::wstring_view::npos) break;
        start = end + 1;
    }
    const auto slash = name.find(L'/');
    if (slash == std::wstring_view::npos) {
        for (const auto allowed : {executableName, assistantName, L"installation.json",
                 L"build-identity.json", L"qt.conf"})
            if (sameName(name, allowed)) return true;
        return name.size() > 4 && sameName(name.substr(name.size() - 4), L".dll");
    }
    const auto parent = name.substr(0, slash);
    return sameName(parent, L"plugins") || sameName(parent, L"translations") ||
        sameName(parent, L"Lang") || sameName(parent, L"licenses");
}

Inventory parseInventory(std::string_view bytes)
{
    constexpr std::string_view header = "huhucapture-portable-v1\n";
    if (!bytes.starts_with(header) || bytes.size() > inventoryLimit)
        throw std::runtime_error("Invalid portable inventory header");
    bytes.remove_prefix(header.size());
    Inventory result;
    std::uint64_t total{};
    while (!bytes.empty()) {
        const auto end = bytes.find('\n');
        if (end == std::string_view::npos || result.size() == 8192)
            throw std::runtime_error("Invalid portable inventory length");
        const auto line = bytes.substr(0, end);
        bytes.remove_prefix(end + 1);
        const auto sizeEnd = line.find('\t', 65);
        if (line.size() < 68 || line[64] != '\t' || sizeEnd == std::string_view::npos ||
            !std::ranges::all_of(line.substr(0, 64), [](char c) {
                return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
            }))
            throw std::runtime_error("Invalid portable inventory digest");
        std::uint64_t length{};
        const auto parsed = std::from_chars(line.data() + 65, line.data() + sizeEnd, length);
        if (parsed.ec != std::errc{} || parsed.ptr != line.data() + sizeEnd || length > fileLimit ||
            length > expandedLimit - total)
            throw std::runtime_error("Invalid portable inventory size");
        const auto path = wide(line.substr(sizeEnd + 1));
        if (!managedPath(path) || !result.emplace(path, File{length, std::string(line.substr(0, 64))}).second)
            throw std::runtime_error("Invalid or duplicate portable inventory path");
        total += length;
    }
    for (const auto& [path, file] : result) {
        for (auto slash = path.find(L'/'); slash != std::wstring::npos; slash = path.find(L'/', slash + 1))
            if (result.contains(path.substr(0, slash))) throw std::runtime_error("Portable inventory aliases a directory");
    }
    for (const auto required : {executableName, L"installation.json", L"build-identity.json"})
        if (!result.contains(required) || !result.at(required).bytes)
            throw std::runtime_error("Portable inventory is missing an essential file");
    return result;
}

std::string serializeInventory(const Inventory& inventory)
{
    std::string bytes = "huhucapture-portable-v1\n";
    for (const auto& [path, file] : inventory)
        bytes += file.sha256 + '\t' + std::to_string(file.bytes) + '\t' + utf8(path) + '\n';
    return bytes;
}

} // namespace HuhuCapture::Platform::PortableUpdate
