// Run only Save As editor cases on a separate, non-interactive Windows desktop.
// Desktops in one window station share the clipboard, so exclude copy cases.
#include <windows.h>
#include <iostream>
#include <string>

int wmain(int argc, wchar_t** argv)
{
    const std::wstring series = argc == 2 ? argv[1] : L"";
    if (series != L"aa" && series != L"ab" && series != L"fixed") return 2;
    const std::wstring root = L"temp/dev/2026-12-12-performance-1000x/win/";
    auto command = L"python.exe -B tests/qt/performance/compare.py " + root + series +
        L".jsonl --isolated --pairs 10 --a " + root + L"abuild/RelWithDebInfo/desktop_performance.exe";
    if (series == L"aa")
        command += L" --seed 2026122401";
    else {
        command += series == L"ab" ? L" --seed 2026122402" : L" --seed 2026122403";
        command += L" --b artifacts/cmake/application-windows/RelWithDebInfo/desktop_performance.exe";
    }
    command += L" --cases editor-small editor-sparse editor-overlap";

    auto name = L"huhucapture_editor_" + std::to_wstring(GetCurrentProcessId());
    auto desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop) {
        std::cerr << "CreateDesktop failed: " << GetLastError() << '\n';
        return 3;
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.lpDesktop = name.data();
    PROCESS_INFORMATION child{};
    DWORD status = 1;
    if (CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, nullptr, &startup, &child)) {
        CloseHandle(child.hThread);
        if (WaitForSingleObject(child.hProcess, INFINITE) == WAIT_OBJECT_0)
            GetExitCodeProcess(child.hProcess, &status);
        CloseHandle(child.hProcess);
    } else {
        std::cerr << "CreateProcess failed: " << GetLastError() << '\n';
    }
    CloseDesktop(desktop);
    return static_cast<int>(status);
}
