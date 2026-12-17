#import <AppKit/AppKit.h>

#include "platform/macos/DesktopFiles.h"

namespace HuhuCapture::Platform::MacOS {

Desktop::Failure trashFile(const QString& path, QString& destination)
{
    @autoreleasepool {
        NSURL* file = [NSURL fileURLWithPath:path.toNSString() isDirectory:NO];
        NSError* error = nil;
        NSURL* trashed = nil;
        if (![NSFileManager.defaultManager trashItemAtURL:file resultingItemURL:&trashed error:&error])
            return {Desktop::Error::RecycleFailed, error.code, QString::fromNSString(error.localizedDescription)};
        destination = QString::fromNSString(trashed.path);
        return {};
    }
}

Desktop::Failure reveal(const QString& path, bool selectFile)
{
    @autoreleasepool {
        NSWorkspace* workspace = NSWorkspace.sharedWorkspace;
        // selectFile:inFileViewerRootedAtPath: reports actual submission
        // failure, unlike the fire-and-forget activateFileViewerSelectingURLs:.
        const BOOL accepted = selectFile ?
            [workspace selectFile:path.toNSString() inFileViewerRootedAtPath:@""] :
            [workspace openURL:[NSURL fileURLWithPath:path.toNSString() isDirectory:YES]];
        if (!accepted)
            return {Desktop::Error::FileOperation, 0, QStringLiteral("Finder could not open the requested location")};
        return {};
    }
}

} // namespace HuhuCapture::Platform::MacOS
