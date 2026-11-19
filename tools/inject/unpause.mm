#import <Cocoa/Cocoa.h>
#include "nf_inject.h"
extern "C" void mk_log(const char *fmt, ...);

extern "C" void nf_inject_main(const NfEnv *env) {
    NSWindow *w = [NSApp keyWindow];
    if (!w) {
        for (NSWindow *win in [NSApp windows]) {
            if ([win isVisible]) { w = win; break; }
        }
    }
    mk_log("INJ unpause: window=%p, title='%s'", w, w ? [[w title] UTF8String] : "");

    // 1. Post key code 49 (spacebar)
    NSString *s = @" ";
    NSEvent *down = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                     location:NSZeroPoint
                                modifierFlags:0
                                    timestamp:[[NSProcessInfo processInfo] systemUptime]
                                 windowNumber:w ? [w windowNumber] : 0
                                      context:nil
                                   characters:s
                  charactersIgnoringModifiers:s
                                    isARepeat:NO
                                      keyCode:49];
    NSEvent *up = [NSEvent keyEventWithType:NSEventTypeKeyUp
                                   location:NSZeroPoint
                              modifierFlags:0
                                  timestamp:[[NSProcessInfo processInfo] systemUptime]
                               windowNumber:w ? [w windowNumber] : 0
                                    context:nil
                                 characters:s
                charactersIgnoringModifiers:s
                                  isARepeat:NO
                                    keyCode:49];
    [NSApp postEvent:down atStart:NO];
    [NSApp postEvent:up atStart:NO];

    // 2. Post key code 23 (key '5' for Speed 5)
    NSString *s5 = @"5";
    NSEvent *d5 = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                   location:NSZeroPoint
                              modifierFlags:0
                                  timestamp:[[NSProcessInfo processInfo] systemUptime]
                               windowNumber:w ? [w windowNumber] : 0
                                    context:nil
                                 characters:s5
                charactersIgnoringModifiers:s5
                                  isARepeat:NO
                                    keyCode:23];
    NSEvent *u5 = [NSEvent keyEventWithType:NSEventTypeKeyUp
                                   location:NSZeroPoint
                              modifierFlags:0
                                  timestamp:[[NSProcessInfo processInfo] systemUptime]
                               windowNumber:w ? [w windowNumber] : 0
                                    context:nil
                                 characters:s5
                charactersIgnoringModifiers:s5
                                  isARepeat:NO
                                    keyCode:23];
    [NSApp postEvent:d5 atStart:NO];
    [NSApp postEvent:u5 atStart:NO];

    mk_log("INJ unpause: Space and '5' successfully posted to NSApp event queue!");
}
