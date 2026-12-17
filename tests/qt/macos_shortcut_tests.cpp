#include "services/desktop/AutoStart.h"
#include "services/desktop/GlobalShortcut.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QThread>
#include <iostream>
#include <stdexcept>

using namespace HuhuCapture::Desktop;
namespace {
void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

ShortcutFailure bindKeys(GlobalShortcut& owner, const QStringList& keys, GlobalShortcut::Persist persist = {})
{
    ShortcutFailure result;
    quint64 received{};
    auto connection = QObject::connect(&owner, &GlobalShortcut::bindingFinished, &owner,
        [&](quint64 token, const ShortcutFailure& failure) { received = token; result = failure; });
    const auto request = owner.bind(keys, nullptr, std::move(persist));
    QElapsedTimer elapsed;
    elapsed.start();
    while (!received && elapsed.elapsed() < 3000) {
        QGuiApplication::processEvents();
        QThread::msleep(1);
    }
    QObject::disconnect(connection);
    require(request && received == request, "one queued shortcut result");
    return result;
}
}

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    try {
        AutoStart startup(QGuiApplication::applicationFilePath());
        bool saved{};
        const auto invalid = startup.setEnabled(true, [&] { saved = true; return true; });
        require(!saved && invalid.error == AutoStartError::InvalidExecutable, "unbundled probe cannot register a login item");

        GlobalShortcut a, b;
        a.initialize();
        b.initialize();
        const auto first = parseShortcut(QStringLiteral("Ctrl+Shift+F17"));
        const auto second = parseShortcut(QStringLiteral("Ctrl+Shift+F18"));
        if (app.platformName() != QStringLiteral("cocoa")) {
            require(a.snapshot().editing == ShortcutEditing::Unavailable &&
                bindKeys(a, first).code == ShortcutError::Unavailable, "offscreen cannot claim a native shortcut");
            return 0;
        }
        require(!bindKeys(a, first) && a.snapshot().actualTrigger == QStringLiteral("⇧⌘F17"), "registered native shortcut");
        require(bindKeys(b, first).code == ShortcutError::Conflict, "duplicate registration must conflict");
        require(bindKeys(a, second, [] { return false; }).code == ShortcutError::SaveFailed, "failed persistence reported");
        require(a.snapshot().registered && a.snapshot().requestedKeys == first && !bindKeys(b, second),
            "old binding retained and candidate released");
        require(!a.setCaptureActive(true) && !a.snapshot().registered, "suspension releases the binding");
        require(!bindKeys(b, first), "another client acquires the released binding");
        require(a.setCaptureActive(false).code == ShortcutError::RestoreFailed && !a.snapshot().registered,
            "failed restore cannot report active");
        b.shutdown();
        require(!bindKeys(a, first), "real registration available after shutdown");
        a.shutdown();
        std::cout << "PASS native Carbon registration, conflict, rollback, suspension and shutdown\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << "FAIL " << error.what() << '\n'; return 1; }
}
