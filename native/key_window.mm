#include "key_window.hpp"

#import <Cocoa/Cocoa.h>

namespace {
constexpr unsigned short kEscape = 53;

void stop_app() {
  [NSApp stop:nil];
  // stop only takes effect after one more event.
  [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                      location:NSZeroPoint
                                 modifierFlags:0
                                     timestamp:0
                                  windowNumber:0
                                       context:nil
                                       subtype:0
                                         data1:0
                                         data2:0]
           atStart:YES];
}
}  // namespace

// Keeps the text in the window up to date, and ends the program's loop when the window closes.
@interface VelaireKeyWindow : NSObject <NSWindowDelegate>
@property(nonatomic) NSTextField* label;
@property(nonatomic) NSString* text;
@property(nonatomic) int wanted;
@property(nonatomic) int presses;
@property(nonatomic) BOOL active;
- (void)show;
@end

@implementation VelaireKeyWindow
- (void)show {
  NSString* text = self.active ? self.text : @"Click this window first, so your keys come here.";
  if (self.wanted > 0) {
    text = [text stringByAppendingFormat:@"\n\n%d of %d", self.presses, self.wanted];
  }
  self.label.stringValue = text;
}
- (void)windowDidBecomeKey:(NSNotification*)notification {
  self.active = YES;
  [self show];
}
- (void)windowDidResignKey:(NSNotification*)notification {
  self.active = NO;
  [self show];
}
- (void)windowWillClose:(NSNotification*)notification {
  stop_app();
}
@end

namespace velaire {

void run_key_window(const std::string& text, int wanted,
                    const std::function<bool(std::int64_t)>& on_press) {
  @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    const NSRect frame = NSMakeRect(0, 0, 520, 180);
    NSWindow* window =
        [[NSWindow alloc] initWithContentRect:frame
                                    styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                      backing:NSBackingStoreBuffered
                                        defer:NO];
    window.releasedWhenClosed = NO;
    window.title = @"Velaire";
    NSTextField* label = [NSTextField wrappingLabelWithString:@""];
    label.selectable = NO;  // or a click on the text would take the keyboard
    label.font = [NSFont systemFontOfSize:20];
    label.frame = NSInsetRect(frame, 24, 24);
    [window.contentView addSubview:label];

    VelaireKeyWindow* state = [[VelaireKeyWindow alloc] init];
    state.label = label;
    state.text = [NSString stringWithUTF8String:text.c_str()];
    state.wanted = wanted;
    [state show];
    window.delegate = state;

    // Sees every key before any part of the window does, so a click can't take the keys away.
    id monitor = [NSEvent
        addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                     handler:^NSEvent*(NSEvent* event) {
                                       if (event.isARepeat) return nil;  // a held key
                                       if (event.keyCode == kEscape) {
                                         stop_app();
                                         return nil;
                                       }
                                       const bool more = on_press(
                                           static_cast<std::int64_t>(event.timestamp * 1e9));
                                       // Only now, so drawing is never part of the measured time.
                                       ++state.presses;
                                       [state show];
                                       if (!more) stop_app();
                                       return nil;  // macOS beeps for a key that nobody took
                                     }];
    [window center];
    [window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    [NSApp run];
    [NSEvent removeMonitor:monitor];
    window.delegate = nil;
    [window orderOut:nil];
  }
}

}  // namespace velaire
