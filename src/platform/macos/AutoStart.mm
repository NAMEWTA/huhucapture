#import <Foundation/Foundation.h>
#import <ServiceManagement/ServiceManagement.h>

#include "services/desktop/AutoStart.h"
#include "services/desktop/LaunchCommand.h"

#include <QFileInfo>

namespace HuhuCapture::Desktop {
namespace {

AutoStartSnapshot inspect(SMAppService* service)
{
    if (!service) return {false, false, AutoStartError::InvalidExecutable};
    switch (service.status) {
    case SMAppServiceStatusEnabled: return {true, true};
    case SMAppServiceStatusNotRegistered: return {false, true};
    case SMAppServiceStatusRequiresApproval: return {false, false, AutoStartError::RequiresApproval};
    case SMAppServiceStatusNotFound: return {false, false, AutoStartError::Unavailable};
    }
    return {false, false, AutoStartError::Read};
}

AutoStartError change(SMAppService* service, bool enabled)
{
    const auto before = inspect(service);
    if (!before.canChange) return before.error;
    if (before.enabled == enabled) return AutoStartError::ChangedOnDisk;
    const BOOL ok = enabled ? [service registerAndReturnError:nil] : [service unregisterAndReturnError:nil];
    const auto actual = inspect(service);
    if (actual.error != AutoStartError::None) return actual.error;
    if (!ok) return AutoStartError::Write;
    return actual.enabled == enabled ? AutoStartError::None : AutoStartError::ChangedOnDisk;
}

} // namespace

struct AutoStart::Private {
    QString executable;

    SMAppService* service() const
    {
        NSBundle* app = NSBundle.mainBundle;
        if (!persistentLaunchExecutable(executable) || !app.bundleIdentifier.length ||
            QFileInfo(executable) != QFileInfo(QString::fromNSString(app.executablePath))) return nil;

        NSString* identifier = [app.bundleIdentifier stringByAppendingString:@".login"];
        NSURL* url = [app.bundleURL URLByAppendingPathComponent:@"Contents/Library/LoginItems/huhucapture-login.app"];
        NSBundle* helper = [NSBundle bundleWithURL:url];
        if (![helper.bundleIdentifier isEqualToString:identifier] || !helper.executablePath ||
            ![NSFileManager.defaultManager isExecutableFileAtPath:helper.executablePath]) return nil;
        return [SMAppService loginItemServiceWithIdentifier:identifier];
    }
};

AutoStart::AutoStart(QString executable) : d(std::make_unique<Private>(std::move(executable))) {}
AutoStart::~AutoStart() = default;
AutoStartSnapshot AutoStart::snapshot() const { return inspect(d->service()); }

AutoStartResult AutoStart::setEnabled(bool enabled, const std::function<bool()>& persist)
{
    SMAppService* service = d->service();
    const auto before = inspect(service);
    if (!before.canChange) return {before.error, before};
    const bool changed = before.enabled != enabled;
    if (changed) {
        const auto error = change(service, enabled);
        if (error != AutoStartError::None) return {error, inspect(service)};
    }
    bool saved = false;
    try { saved = !persist || persist(); } catch (...) {}
    if (saved) {
        const auto actual = inspect(service);
        return {actual.canChange && actual.enabled == enabled ? AutoStartError::None : AutoStartError::ChangedOnDisk, actual};
    }
    // Re-read before rollback. A user's action in System Settings takes
    // precedence over restoring the state observed before the write.
    const auto restored = changed ? change(service, before.enabled) : AutoStartError::None;
    return {restored == AutoStartError::None ? AutoStartError::SaveFailed : AutoStartError::RollbackFailed,
            inspect(service)};
}

} // namespace HuhuCapture::Desktop
