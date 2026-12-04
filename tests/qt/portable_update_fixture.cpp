#include "app/DesktopApplication.h"
#include "services/config/SettingsStore.h"
#include "services/files/QtPaths.h"
#include "services/update/PortableInstaller.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <stdexcept>

namespace update = HuhuCapture::Platform::PortableUpdate;
namespace service = HuhuCapture::Updates;
namespace app = HuhuCapture::Application;
namespace config = HuhuCapture::Config;
using HuhuCapture::Files::nativePath;

namespace {
QByteArray read(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) throw std::runtime_error("Read actual portable fixture input");
    return file.readAll();
}

void interrupt(const QCommandLineParser& args)
{
    const auto exe = nativePath(args.value(QStringLiteral("old-executable"))).make_preferred();
    const auto archive = args.value(QStringLiteral("zip"));
    const auto portable = config::resolvePortableDirectory(args.value(QStringLiteral("portable-dir")), {});
    std::atomic_bool cancelled{false};
    const auto prepared = service::preparePortableUpdate(
        HuhuCapture::Files::qtPath(exe), portable, archive,
        args.value(QStringLiteral("zip-sha256")).toLatin1(), args.value(QStringLiteral("zip-size")).toULongLong(),
        args.value(QStringLiteral("target-version")), read(args.value(QStringLiteral("old-build-info"))),
        read(args.value(QStringLiteral("new-build-info"))), cancelled);
    const auto workspace = prepared->workspace;
    const auto oldFiles = update::parseInventory(update::read(workspace / update::oldInventoryName, update::inventoryLimit));
    const auto newFiles = update::parseInventory(update::read(workspace / update::newInventoryName, update::inventoryLimit));
    const auto plan = update::changes(oldFiles, newFiles);
    update::writeNew(workspace / update::pendingName, "");
    const auto index = plan.size() - 1;
    update::moveKnown(exe, update::numberedFile(workspace, true, index), *plan.back().oldFile);
    for (std::size_t entry = index; entry-- > 0;) {
        if (!plan[entry].oldFile || !plan[entry].newFile) continue;
        const auto target = (exe.parent_path() / plan[entry].path).make_preferred();
        update::moveKnown(target, update::numberedFile(workspace, true, entry), *plan[entry].oldFile);
        update::moveKnown(update::numberedFile(workspace, false, entry), target, *plan[entry].newFile);
        TerminateProcess(GetCurrentProcess(), 42);
        throw std::runtime_error("Interrupt the native fixture after a real backup and replacement");
    }
    throw std::runtime_error("The two package versions have no changed metadata");
}

QWidget* settingsWindow()
{
    for (auto* widget : QApplication::topLevelWidgets())
        if (widget->objectName() == QStringLiteral("settingsWindow")) return widget;
    return nullptr;
}
} // namespace

int main(int argc, char** argv)
{
    QApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("huhucapture"));
    application.setApplicationVersion(QStringLiteral("0.0.0"));
    application.setQuitOnLastWindowClosed(false);
    QCommandLineParser args;
    args.addOption(QCommandLineOption(QStringLiteral("auto-start")));
    args.addOption(QCommandLineOption(QStringLiteral("expect-rejection")));
    args.addOption(QCommandLineOption(QStringLiteral("interrupt-before-lock")));
    for (const auto* name : {"portable-dir", "origin", "downloads", "old-executable", "zip",
             "zip-size", "zip-sha256", "target-version", "old-build-info", "new-build-info"})
        args.addOption({QString::fromLatin1(name), QString::fromLatin1(name), QStringLiteral("value")});
    args.process(application);
    try {
        if (args.isSet(QStringLiteral("interrupt-before-lock"))) {
            const auto root = nativePath(args.value(QStringLiteral("old-executable"))).make_preferred().parent_path();
            const auto pins = update::pinDirectory(root);
            update::createWorkspace(root / update::workspaceName);
            TerminateProcess(GetCurrentProcess(), 43);
            return 2;
        }
        if (args.isSet(QStringLiteral("old-executable"))) { interrupt(args); return 2; }
        app::DesktopApplicationPaths paths;
        paths.persistentExecutable = application.applicationFilePath();
        paths.portableDirectory = config::resolvePortableDirectory(args.value(QStringLiteral("portable-dir")), {});
        if (paths.portableDirectory.isEmpty()) throw std::runtime_error("Use an isolated fixture configuration scope");
        paths.settingsFile = config::settingsPath(config::PathPolicy::WindowsLegacy, application.applicationDirPath(),
            {}, paths.portableDirectory);
        paths.runtimeDirectory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        paths.dataDirectory = paths.portableDirectory;
        paths.archiveDirectory = paths.portableDirectory + QStringLiteral("/media");
        if (args.isSet(QStringLiteral("origin"))) {
            paths.loopbackUpdateOrigin = QUrl(args.value(QStringLiteral("origin")));
            paths.updateDownloadsDirectory = args.value(QStringLiteral("downloads"));
        }
        service::PortableStartup startup;
        startup.begin(application.applicationVersion(), paths.portableDirectory, {});
        app::DesktopApplication desktop(std::move(paths));
        QObject::connect(&desktop, &app::DesktopApplication::exitReady, &application, &QApplication::exit);
        QTimer observed;
        if (args.isSet(QStringLiteral("origin"))) {
            QObject::connect(&desktop, &app::DesktopApplication::started, &application, [&] {
                desktop.showSettings();
                auto* window = settingsWindow();
                auto* about = window ? window->findChild<QPushButton*>(QStringLiteral("settingsNavigation2")) : nullptr;
                if (!about) { application.exit(2); return; }
                about->click();
                auto* apply = window->findChild<QPushButton*>(QStringLiteral("settingsApplyPortableUpdate"));
                auto* download = window->findChild<QPushButton*>(QStringLiteral("settingsDownloadUpdate"));
                if (!apply || !apply->isEnabled() || !apply->isVisible() || !apply->property("primary").toBool() ||
                    !download || !download->isEnabled() || !download->isVisible() || download->property("primary").toBool()) {
                    application.exit(2);
                    return;
                }
                apply->click();
                if (args.isSet(QStringLiteral("expect-rejection"))) {
                    auto* status = window->findChild<QLabel*>(QStringLiteral("settingsUpdateStatus"));
                    QObject::connect(&observed, &QTimer::timeout, window, [&, apply, status] {
                        if (apply->isEnabled() && status && status->text().contains(QStringLiteral("Could not prepare"))) {
                            qInfo() << status->toolTip();
                            observed.stop();
                            desktop.requestExit();
                        }
                    });
                    observed.start(50);
                }
            });
        }
        HuhuCapture::Core::StartupRequest request;
        request.background = true;
        if (!desktop.start(request)) return 2;
        QTimer::singleShot(180000, &application, [&] { application.exit(3); });
        return application.exec();
    } catch (const std::exception& error) {
        qWarning() << error.what();
        return 2;
    }
}
