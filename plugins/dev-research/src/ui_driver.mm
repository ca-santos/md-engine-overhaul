// UI driver (test tool, Phase 6): runs inside the game process, reads commands from the file named by MK_UI_CMDS
// (appended to over time), executes them and appends results to MK_UI_OUT. In-process input injection needs no Accessibility
// permission: events are posted to the application's own queue ([NSApp postEvent:atStart:] is thread-safe) and the window is
// captured with CGWindowListCreateImage. Commands (one per line):
//   info | scroll X Y N (N<0 zooms out) | click X Y | move X Y | key KEYCODE [chars] | wait SECONDS | shot NAME | front
// Coordinates are window points with origin at the top-left (like the screenshots). The HOI4 menu layout is NOT proportional
// across resolutions: the scripted flows in tests/run_gameplay.sh are calibrated for a 1920x1080 window only.
#import <Cocoa/Cocoa.h>
#import <ImageIO/ImageIO.h>
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern "C" {
#include "modkit.h"
}
static FILE *g_out;
static void out(const char *fmt, ...) { if (!g_out) return; va_list ap; va_start(ap, fmt); vfprintf(g_out, fmt, ap); va_end(ap); fputc('\n', g_out); fflush(g_out); }
static NSWindow *game_window() {
    NSWindow *best = nil; double ba = 0;                                  // the game window = largest window
    for (NSWindow *w in [NSApp windows]) { double a = [w frame].size.width * [w frame].size.height; if (a > ba) { ba = a; best = w; } }
    return best;
}
static void post(NSEvent *e) { if (e) [NSApp postEvent:e atStart:NO]; }
static void mouse(NSEventType t, double x, double y, int clicks) {
    NSWindow *w = game_window(); if (!w) { out("no window"); return; }
    // the game reads the REAL cursor position for hover/click targeting, so warp the cursor first (needs no permission)
    NSRect wf = [w frame]; CGWarpMouseCursorPosition(CGPointMake(wf.origin.x + x, (wf.origin.y == 0 ? 0 : 0) + y));
    NSRect cf = [[w contentView] frame];
    NSPoint p = NSMakePoint(x, cf.size.height - y);
    post([NSEvent mouseEventWithType:t location:p modifierFlags:0 timestamp:[[NSProcessInfo processInfo] systemUptime]
                        windowNumber:[w windowNumber] context:nil eventNumber:0 clickCount:clicks pressure:(t == NSEventTypeLeftMouseUp || t == NSEventTypeMouseMoved) ? 0.0 : 1.0]);
}
static void key(unsigned short code, const char *chars, NSEventModifierFlags mods = 0) {
    NSWindow *w = game_window(); if (!w) { out("no window"); return; }
    NSString *s = [NSString stringWithUTF8String:chars ? chars : ""];
    for (int down = 1; down >= 0; down--) {
        post([NSEvent keyEventWithType:down ? NSEventTypeKeyDown : NSEventTypeKeyUp location:NSZeroPoint modifierFlags:mods
                             timestamp:[[NSProcessInfo processInfo] systemUptime] windowNumber:[w windowNumber] context:nil
                            characters:s charactersIgnoringModifiers:s isARepeat:NO keyCode:code]);
        usleep(60000);
    }
}
static int us_keycode(char c, bool *shift) {                     // US ANSI layout virtual key codes (Carbon kVK_ANSI_*)
    static const struct { char c; int code; } T[] = {{'a',0},{'s',1},{'d',2},{'f',3},{'h',4},{'g',5},{'z',6},{'x',7},{'c',8},{'v',9},{'b',11},{'q',12},{'w',13},{'e',14},{'r',15},
        {'y',16},{'t',17},{'1',18},{'2',19},{'3',20},{'4',21},{'6',22},{'5',23},{'=',24},{'9',25},{'7',26},{'-',27},{'8',28},{'0',29},{']',30},{'o',31},{'u',32},{'[',33},
        {'i',34},{'p',35},{'l',37},{'j',38},{'k',40},{';',41},{',',43},{'/',44},{'n',45},{'m',46},{'.',47}};
    *shift = false; if (c >= 'A' && c <= 'Z') { *shift = true; c = c - 'A' + 'a'; }
    if (c == '_') { *shift = true; return 27; }
    if (c == ' ') return 49; if (c == '\n') return 36;
    for (auto &e : T) if (e.c == c) return e.code;
    return -1;
}
static void type_text(const char *t) {
    for (const char *c = t; *c; c++) {
        bool sh; int code = us_keycode(*c, &sh); if (code < 0) { out("type: no keycode for '%c'", *c); continue; }
        char ch[2] = {*c, 0}; key((unsigned short)code, ch, sh ? NSEventModifierFlagShift : 0); usleep(80000);
    }
}
static void shot(const char *name) {
    NSWindow *w = game_window(); if (!w) { out("shot %s: no window", name); return; }
    typedef CGImageRef (*cap_fn)(CGRect, uint32_t, uint32_t, uint32_t);                 // marked unavailable in the newest SDKs: resolve at run time
    cap_fn cap = (cap_fn)dlsym(RTLD_DEFAULT, "CGWindowListCreateImage");
    if (!cap) { out("shot %s: CGWindowListCreateImage not available on this OS (use `screencapture -l <id>` from outside)", name); return; }
    CGImageRef img = cap(CGRectNull, 8 /*IncludingWindow*/, (uint32_t)[w windowNumber], 1 /*BoundsIgnoreFraming*/);
    if (!img) { out("shot %s: capture failed (window id %ld, visible=%d, miniaturized=%d)", name, (long)[w windowNumber], [w isVisible], [w isMiniaturized]); return; }
    const char *dir = getenv("MK_UI_SHOTS"); char path[1024]; snprintf(path, sizeof path, "%s/%s.png", dir ? dir : ".", name);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8 *)path, strlen(path), false);
    CGImageDestinationRef d = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, nullptr);
    CGImageDestinationAddImage(d, img, nullptr); bool ok = CGImageDestinationFinalize(d);
    out("shot %s: %s (%zux%zu) %s", name, ok ? "saved" : "FAILED", CGImageGetWidth(img), CGImageGetHeight(img), path);
    CFRelease(d); CFRelease(url); CGImageRelease(img);
}
static void *loop(void *) {
    const char *cmds = getenv("MK_UI_CMDS"), *outp = getenv("MK_UI_OUT"); if (!cmds || !outp) return nullptr;
    g_out = fopen(outp, "a"); long off = 0;
    out("ui_driver ready (pid %d)", getpid());
    for (;;) {
        usleep(300000);
        FILE *f = fopen(cmds, "r"); if (!f) continue;
        fseek(f, off, SEEK_SET); char line[512];
        while (fgets(line, sizeof line, f)) {
            off = ftell(f); line[strcspn(line, "\r\n")] = 0; if (!line[0] || line[0] == '#') continue;
            out("> %s", line); double a = 0, b = 0; char nm[200] = {0}; int kc = 0;
            @autoreleasepool {
                if (!strcmp(line, "list")) {
                    for (NSWindow *w in [NSApp windows]) out("  window id=%ld title='%s' frame=%.0f,%.0f %.0fx%.0f visible=%d key=%d mini=%d level=%ld", (long)[w windowNumber], [[w title] UTF8String], [w frame].origin.x, [w frame].origin.y, [w frame].size.width, [w frame].size.height, [w isVisible], [w isKeyWindow], [w isMiniaturized], (long)[w level]);
                } else if (!strcmp(line, "info")) {
                    NSWindow *w = game_window();
                    if (w) out("window id=%ld frame=%.0f,%.0f %.0fx%.0f visible=%d key=%d mini=%d screen=%s windows=%lu app_active=%d", (long)[w windowNumber], [w frame].origin.x, [w frame].origin.y, [w frame].size.width, [w frame].size.height, [w isVisible], [w isKeyWindow], [w isMiniaturized], [[[w screen] localizedName] UTF8String], (unsigned long)[[NSApp windows] count], [NSApp isActive]);
                    else out("no window");
                } else if (sscanf(line, "click %lf %lf", &a, &b) == 2) { mouse(NSEventTypeMouseMoved, a, b, 0); usleep(200000); mouse(NSEventTypeLeftMouseDown, a, b, 1); usleep(90000); mouse(NSEventTypeLeftMouseUp, a, b, 1); }
                else if (sscanf(line, "move %lf %lf", &a, &b) == 2) mouse(NSEventTypeMouseMoved, a, b, 0);
                else if (sscanf(line, "key %d %199s", &kc, nm) >= 1) key((unsigned short)kc, nm[0] ? nm : "");
                else if (!strncmp(line, "type ", 5)) type_text(line + 5);
                else if (sscanf(line, "scroll %lf %lf %d", &a, &b, &kc) == 3) { mouse(NSEventTypeMouseMoved, a, b, 0); usleep(150000); for (int i = 0; i < (kc < 0 ? -kc : kc); i++) { CGEventRef ce = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 1, kc < 0 ? -3 : 3); NSEvent *ne = [NSEvent eventWithCGEvent:ce]; CFRelease(ce); post(ne); usleep(80000); } }
                else if (!strcmp(line, "enter")) key(36, "\r");
                else if (sscanf(line, "wait %lf", &a) == 1) sleep((unsigned)a);
                else if (sscanf(line, "shot %199s", nm) == 1) shot(nm);
                else if (!strcmp(line, "front")) { NSWindow *w = game_window(); if (w) { [NSApp activateIgnoringOtherApps:YES]; [w deminiaturize:nil]; [w makeKeyAndOrderFront:nil]; out("front requested"); } }
                else out("unknown command");
            }
        }
        fclose(f);
    }
    return nullptr;
}
__attribute__((constructor)) static void start() { pthread_t t; pthread_create(&t, nullptr, loop, nullptr); pthread_detach(t); }
