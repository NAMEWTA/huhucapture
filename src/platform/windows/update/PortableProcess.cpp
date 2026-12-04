#include "platform/windows/update/PortableUpdate.h"

#include <memory>
#include <stdexcept>
#include <system_error>

namespace HuhuCapture::Platform::PortableUpdate {
namespace {
[[noreturn]] void fail(const char* operation)
{
    throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), operation);
}
}

std::wstring quote(std::wstring_view value)
{
    std::wstring command(1, L'"');
    std::size_t slashes{};
    for (const auto character : value) {
        if (character == L'\\') { ++slashes; continue; }
        command.append(character == L'"' ? 2 * slashes + 1 : slashes, L'\\');
        slashes = 0;
        command += character;
    }
    command.append(2 * slashes, L'\\');
    return command + L'"';
}

Handle launch(const fs::path& program, std::wstring arguments, std::span<const HANDLE> handles)
{
    const auto pins = pinDirectory(program.parent_path());
    auto file = openFile(program);
    std::wstring command = quote(program.native()) + std::move(arguments);
    STARTUPINFOEXW startup{};
    struct Attributes {
        std::unique_ptr<std::byte[]> storage;
        PPROC_THREAD_ATTRIBUTE_LIST list{};
        ~Attributes() { if (list) DeleteProcThreadAttributeList(list); }
    } attributes;
    if (!handles.empty()) {
        SIZE_T size{};
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        if (!size) fail("Size inherited handle list");
        attributes.storage = std::make_unique<std::byte[]>(size);
        auto* list = reinterpret_cast<PPROC_THREAD_ATTRIBUTE_LIST>(attributes.storage.get());
        if (!InitializeProcThreadAttributeList(list, 1, 0, &size)) fail("Initialize inherited handle list");
        attributes.list = list;
        if (!UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                const_cast<HANDLE*>(handles.data()), handles.size_bytes(), nullptr, nullptr))
            fail("Select inherited update handles");
    }
    startup.lpAttributeList = attributes.list;
    startup.StartupInfo.cb = handles.empty() ? sizeof(STARTUPINFOW) : sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, !handles.empty(),
            handles.empty() ? 0 : EXTENDED_STARTUPINFO_PRESENT,
            nullptr, program.parent_path().c_str(), &startup.StartupInfo, &process))
        fail("Start portable update process");
    CloseHandle(process.hThread);
    return Handle(process.hProcess);
}

} // namespace HuhuCapture::Platform::PortableUpdate
