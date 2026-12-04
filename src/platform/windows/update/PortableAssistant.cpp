#include "platform/windows/update/PortableUpdate.h"

#include <shellapi.h>
#include <array>
#include <memory>
#include <stdexcept>

namespace update = HuhuCapture::Platform::PortableUpdate;
namespace {
HANDLE parseHandle(const wchar_t* text)
{
    std::size_t end{};
    const auto value = std::stoull(text, &end);
    if (!value || text[end] != 0) throw std::runtime_error("Invalid update handoff handle");
    return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
}

std::wstring restartArguments(const update::fs::path& workspace)
{
    const auto portable = update::wide(update::read(workspace / update::configurationName, 4096));
    auto result = std::wstring(L" --auto-start");
    if (!portable.empty()) result += L" " + update::quote(L"--portable-dir=" + portable);
    return result;
}

void waitForExit(HANDLE process, HANDLE drained)
{
    DWORD code{};
    // The real process handle prevents PID reuse. The drain event is only
    // signaled at the application's normal shutdown barrier.
    if (WaitForSingleObject(process, 5 * 60 * 1000) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(process, &code) || code != 0 ||
        WaitForSingleObject(drained, 0) != WAIT_OBJECT_0)
        throw std::runtime_error("The old application did not finish normal shutdown");
}

bool restart(const update::fs::path& root, const update::fs::path& workspace)
{
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    const update::Handle ready(CreateEventW(&security, TRUE, FALSE, nullptr));
    if (!ready) throw std::runtime_error("Create application startup receipt event");
    const auto value = std::to_wstring(reinterpret_cast<std::uintptr_t>(ready.get()));
    const std::array inherit{ready.get()};
    const auto app = update::launch(root / update::executableName,
        restartArguments(workspace) + L" --portable-update-ready=" + value, inherit);
    const std::array wait{ready.get(), app.get()};
    const auto result = WaitForMultipleObjects(static_cast<DWORD>(wait.size()), wait.data(), FALSE, 60000);
    if (result == WAIT_OBJECT_0 && update::pathExists(workspace / update::committedName)) return true;
    // Never kill a running desktop process to free its executable. Its
    // startup watchdog will exit if it cannot complete the receipt, and a
    // user can close a stuck process before using the recovery entry.
    if (WaitForSingleObject(app.get(), 0) != WAIT_OBJECT_0)
        throw std::runtime_error("Close the new application before running recover.exe");
    return false;
}

void run(int count, wchar_t** arguments)
{
    const auto executable = update::modulePath();
    const auto workspace = executable.parent_path();
    const auto root = workspace.parent_path();
    if (workspace.filename() != update::workspaceName || executable.filename() != update::recoveryName)
        throw std::runtime_error("Start the recovery executable from its private update workspace");
    const auto pins = update::pinDirectory(workspace);
    update::checkWorkspace(workspace);
    const bool applying = count == 5 && std::wstring_view(arguments[1]) == L"--apply";
    if (!applying && count != 1) throw std::runtime_error("Invalid portable update request");
    const auto lock = applying ? update::Handle(parseHandle(arguments[4])) :
        update::openFile(workspace / update::lockName, GENERIC_READ, 0);
    if (GetFileType(lock.get()) != FILE_TYPE_DISK) throw std::runtime_error("Invalid update lock");
    if (update::pathExists(workspace / update::committedName) || update::pathExists(workspace / update::revertedName)) return;
    const auto oldFiles = update::parseInventory(update::read(workspace / update::oldInventoryName, update::inventoryLimit));
    const auto newFiles = update::parseInventory(update::read(workspace / update::newInventoryName, update::inventoryLimit));
    const auto plan = update::changes(oldFiles, newFiles);

    if (count == 1) {
        update::revert(root, workspace, plan);
        update::cleanWorkspace(workspace, true);
        return;
    }
    if (update::pathExists(workspace / update::pendingName))
        throw std::runtime_error("Invalid portable update request");
    const update::Handle parent(parseHandle(arguments[2])), drained(parseHandle(arguments[3]));
    waitForExit(parent.get(), drained.get());
    try {
        update::apply(root, workspace, plan);
        if (!restart(root, workspace)) throw std::runtime_error("The new portable application failed to start");
        update::cleanWorkspace(workspace, true);
    } catch (...) {
        // A durable startup receipt wins even if the helper was interrupted
        // between publication and receiving the event.
        if (update::pathExists(workspace / update::committedName)) return;
        update::revert(root, workspace, plan);
        if (!update::pathExists(workspace / update::pendingName)) update::writeNew(workspace / update::revertedName, "");
        update::launch(root / update::executableName, restartArguments(workspace));
        update::cleanWorkspace(workspace, true);
        throw;
    }
}
} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    try {
        int count{};
        const auto release = [](wchar_t** value) { LocalFree(value); };
        const std::unique_ptr<wchar_t*, decltype(release)> arguments(CommandLineToArgvW(GetCommandLineW(), &count), release);
        if (!arguments) throw std::runtime_error("Read portable update arguments");
        run(count, arguments.get());
        return 0;
    } catch (const std::exception& error) {
        const auto utf8 = [&] {
            try { return update::wide(error.what()); }
            catch (...) { return std::wstring(L"Windows could not complete the portable update."); }
        }();
        const auto message = utf8 + L"\n\nIf the application cannot start, close any copies and run .huhucapture-update\\recover.exe from the portable folder.";
        MessageBoxW(nullptr, message.c_str(), L"huhucapture", MB_OK | MB_ICONWARNING);
        return 1;
    }
}
