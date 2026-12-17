#import <AppKit/AppKit.h>

#include "platform/macos/DesktopClipboard.h"
#include <QGuiApplication>

namespace HuhuCapture::Platform::MacOS {

Desktop::Failure publishClipboard(const QByteArray& png, const QUrl& file,
                                  const std::optional<QString>& text, NSPasteboard* destination)
{
    using Desktop::Error;
    if (![NSThread isMainThread]) return {Error::WrongThread, 0, QStringLiteral("Publishing requires the main thread")};
    if (QGuiApplication::platformName() != QStringLiteral("cocoa"))
        return {Error::Unavailable, 0, QStringLiteral("The macOS pasteboard needs a Cocoa application")};
    @autoreleasepool {
        @try {
            NSPasteboardItem* item = [NSPasteboardItem new];
            BOOL prepared = NO;
            if (text) {
                prepared = [item setString:text->toNSString() forType:NSPasteboardTypeString];
            } else if (file.isLocalFile()) {
                NSURL* url = [NSURL fileURLWithPath:file.toLocalFile().toNSString() isDirectory:NO];
                prepared = [item setString:url.absoluteString forType:NSPasteboardTypeFileURL];
            } else if (!png.isEmpty()) {
                // Hold the implicitly shared buffer even across reentrant GUI
                // events. No second full PNG copy on the main thread.
                const QByteArray bytes = png;
                NSData* data = [[NSData alloc] initWithBytesNoCopy:const_cast<char*>(bytes.constData())
                    length:static_cast<NSUInteger>(bytes.size())
                    deallocator:^(void*, NSUInteger) { (void)bytes; }];
                prepared = [item setData:data forType:NSPasteboardTypePNG];
            }
            if (!prepared) return {Error::Encoding, 0, QStringLiteral("Cannot prepare the pasteboard item")};
            NSPasteboard* board = destination ? destination : NSPasteboard.generalPasteboard;
            [board clearContents];
            if (![board writeObjects:@[item]])
                return {Error::ClipboardRejected, 0, QStringLiteral("macOS rejected the pasteboard item")};
            return {};
        } @catch (NSException* exception) {
            return {Error::ClipboardRejected, 0, QString::fromNSString(exception.reason)};
        }
    }
}

} // namespace HuhuCapture::Platform::MacOS
