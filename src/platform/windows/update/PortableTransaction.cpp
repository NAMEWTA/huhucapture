#include "platform/windows/update/PortableUpdate.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <system_error>

namespace HuhuCapture::Platform::PortableUpdate {
namespace {
fs::path targetPath(const fs::path& root, const std::wstring& relative)
{
    auto result = root / relative;
    return result.make_preferred();
}

bool matches(const fs::path& path, const File& expected)
{
    return describe(openFile(path).get()) == expected;
}

void verify(const fs::path& target, const File& expected)
{
    if (!matches(target, expected))
        throw std::runtime_error("A managed portable file was modified: " + utf8(target.filename().native()));
}

void restore(const fs::path& root, const fs::path& workspace, const Change& change, std::size_t index)
{
    const auto target = targetPath(root, change.path);
    const auto backup = numberedFile(workspace, true, index);
    const auto staged = numberedFile(workspace, false, index);
    if (change.newFile && !pathExists(staged)) {
        const auto pins = pinDirectory(target.parent_path());
        if (pathExists(target)) moveKnown(target, staged, *change.newFile);
    }
    if (change.oldFile && pathExists(backup)) moveKnown(backup, target, *change.oldFile);
}
} // namespace

fs::path numberedFile(const fs::path& workspace, bool backup, std::size_t index)
{
    return workspace / ((backup ? L"old-" : L"new-") + std::to_wstring(index));
}

std::vector<Change> changes(const Inventory& oldFiles, const Inventory& newFiles)
{
    std::set<std::wstring, PathOrder> paths;
    for (const auto* files : {&oldFiles, &newFiles})
        for (const auto& [path, file] : *files) paths.insert(path);
    // The executable is the last entry. Retire it first, publish it last and
    // restore it last, so no ordinary launch sees a partly populated tree.
    paths.erase(executableName);
    std::vector<Change> result;
    const auto append = [&](const std::wstring& path) {
        const auto before = oldFiles.find(path), after = newFiles.find(path);
        if (before != oldFiles.end() && after != newFiles.end()) {
            if (before->first != after->first)
                throw std::runtime_error("The new portable package changes a path's spelling");
            if (before->second == after->second) return;
        }
        result.push_back({path, before == oldFiles.end() ? nullptr : &before->second,
            after == newFiles.end() ? nullptr : &after->second});
    };
    for (const auto& path : paths) append(path);
    append(executableName);
    if (result.empty() || result.back().path != executableName)
        throw std::runtime_error("The new portable package needs a new application executable");
    return result;
}

void validatePlan(const fs::path& root, const fs::path& workspace, std::span<const Change> plan)
{
    for (std::size_t index = 0; index < plan.size(); ++index) {
        const auto& change = plan[index];
        const auto target = targetPath(root, change.path);
        // Find every existing ancestor before inspecting a new path. The
        // updater never follows a junction even when the leaf does not exist.
        bool parentExists{};
        const auto pins = pinDirectory(target.parent_path(), false, &parentExists);
        if (change.oldFile) {
            verify(target, *change.oldFile);
        } else if (parentExists && pathExists(target)) {
            throw std::runtime_error("A new portable file conflicts with an existing path: " + utf8(change.path));
        }
        if (change.newFile) verify(numberedFile(workspace, false, index), *change.newFile);
    }
}

void apply(const fs::path& root, const fs::path& workspace, std::span<const Change> plan)
{
    validatePlan(root, workspace, plan);
    writeNew(workspace / pendingName, "");
    for (std::size_t index = plan.size(); index-- > 0;) {
        const auto& change = plan[index];
        if (change.oldFile)
            moveKnown(targetPath(root, change.path), numberedFile(workspace, true, index), *change.oldFile);
    }
    for (std::size_t index = 0; index < plan.size(); ++index) {
        const auto& change = plan[index];
        if (change.newFile)
            moveKnown(numberedFile(workspace, false, index), targetPath(root, change.path), *change.newFile);
    }
}

void revert(const fs::path& root, const fs::path& workspace, std::span<const Change> plan)
{
    if (!pathExists(workspace / pendingName) || pathExists(workspace / revertedName)) return;
    const auto exeIndex = plan.size() - 1;
    // Retire the new executable before restoring any of its libraries. If it
    // is still running or has been replaced by another process, leave all
    // backups available and let the user retry after releasing the conflict.
    const auto executable = root / executableName;
    const auto exeBackup = numberedFile(workspace, true, exeIndex);
    if (pathExists(exeBackup) && pathExists(executable))
        moveKnown(executable, numberedFile(workspace, false, exeIndex), *plan.back().newFile);
    for (std::size_t index = 0; index < plan.size(); ++index)
        restore(root, workspace, plan[index], index);
    writeNew(workspace / revertedName, "");
}

void cleanWorkspace(const fs::path& workspace, bool keepRecovery)
{
    const auto pins = pinDirectory(workspace);
    checkWorkspace(workspace);
    if (pathExists(workspace / pendingName) && !pathExists(workspace / committedName) && !pathExists(workspace / revertedName))
        throw std::runtime_error("Complete the previous portable update by running recover.exe");
    // The workspace has no payload subdirectories. Retain any unexpected
    // contents and never remove anything from the installed tree here.
    std::vector<fs::path> records;
    std::vector<fs::path> payload;
    for (const auto& item : fs::directory_iterator(workspace)) {
        const auto name = item.path().filename().native();
        if (name == recoveryName || name == oldInventoryName || name == newInventoryName ||
            name == configurationName || name == targetVersionName || name == pendingName ||
            name == committedName || name == revertedName) {
            records.push_back(item.path());
        } else if (name != lockName) {
            const std::wstring_view value(name);
            const auto suffix = value.substr((std::min)(value.size(), std::size_t{4}));
            if ((!value.starts_with(L"old-") && !value.starts_with(L"new-")) || suffix.empty() ||
                !std::ranges::all_of(suffix, [](wchar_t c) { return c >= L'0' && c <= L'9'; }))
                throw std::runtime_error("Unexpected file in private update workspace");
            payload.push_back(item.path());
        }
    }
    for (const auto& file : payload) removeFile(file);
    // Keep the terminal receipt valid through cleanup. Removing pending first
    // means an interruption can only leave a completed cleanup to retry.
    if (!keepRecovery) removeFile(workspace / pendingName);
    for (const auto& file : records) {
        const auto name = file.filename();
        if (keepRecovery && (name == recoveryName || name == pendingName ||
                name == committedName || name == revertedName)) continue;
        removeFile(file);
    }
}

} // namespace HuhuCapture::Platform::PortableUpdate
