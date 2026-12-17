#import <AppKit/AppKit.h>

// Login items receive no application arguments. Resolve only our enclosing
// bundle and use the existing background-start CLI, even after a Finder move.
int main()
{
    @autoreleasepool {
        NSBundle* helper = NSBundle.mainBundle;
        NSURL* url = helper.bundleURL;
        for (int i = 0; i < 4; ++i) url = url.URLByDeletingLastPathComponent;
        NSBundle* app = [NSBundle bundleWithURL:url];
        if (!app.bundleIdentifier.length ||
            ![helper.bundleIdentifier isEqualToString:[app.bundleIdentifier stringByAppendingString:@".login"]])
            return EXIT_FAILURE;
        if ([NSRunningApplication runningApplicationsWithBundleIdentifier:app.bundleIdentifier].count)
            return EXIT_SUCCESS;

        NSWorkspaceOpenConfiguration* config = [NSWorkspaceOpenConfiguration configuration];
        config.activates = NO;
        config.addsToRecentItems = NO;
        config.promptsUserIfNeeded = NO;
        config.arguments = @[@"--auto-start"];
        [NSWorkspace.sharedWorkspace openApplicationAtURL:url configuration:config
            completionHandler:^(NSRunningApplication* launched, NSError* error) {
                exit(launched && !error ? EXIT_SUCCESS : EXIT_FAILURE);
            }];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            exit(EXIT_FAILURE);
        });
        dispatch_main();
    }
}
