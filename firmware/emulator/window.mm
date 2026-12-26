#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include <string>
#include <thread>
#include "emu.h"

#define ROUND 114
#define EDGE 24
#define STRIP 56

@interface Glass : NSView
- (EmuLook)look;
- (void)refresh;
- (void)tick;
@end
@implementation Glass {
  uint16_t raw[EMU_W * EMU_H];
  uint32_t rgb[EMU_W * EMU_H];
  uint32_t seen;
  EmuLook look;
  int shake;
  NSPoint at;
}
- (instancetype)initWithFrame:(NSRect)f {
  self = [super initWithFrame:f], seen = ~0u;
  self.wantsLayer = YES, self.layer.backgroundColor = NSColor.blackColor.CGColor;
  self.layer.cornerRadius = ROUND, self.layer.masksToBounds = YES;
  self.layer.borderColor = [NSColor colorWithWhite:0.25 alpha:1].CGColor, self.layer.borderWidth = 1;
  return self;
}
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (EmuLook)look { return look; }
- (void)refresh { seen = ~0u; }
- (void)tick {
  if (emu_picture(raw, look, seen)) {
    const float k = look.lit ? powf(look.light, 1 / 2.2f) : 0;
    uint8_t five[32], six[64];
    for (int i = 0; i < 32; i++) five[i] = lroundf(i * 255 / 31.f * k);
    for (int i = 0; i < 64; i++) six[i] = lroundf(i * 255 / 63.f * k);
    for (int i = 0; i < EMU_W * EMU_H; i++) {
      const uint16_t v = raw[i] >> 8 | raw[i] << 8;
      rgb[i] = five[v >> 11] | six[v >> 5 & 63] << 8 | five[v & 31] << 16 | 0xFFu << 24;
    }
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c = CGBitmapContextCreate(rgb, EMU_W, EMU_H, 8, EMU_W * 4, space, kCGImageAlphaNoneSkipLast);
    CGImageRef i = CGBitmapContextCreateImage(c);
    self.layer.contents = (__bridge id)i;
    CGImageRelease(i), CGContextRelease(c), CGColorSpaceRelease(space);
  }
  shake = look.motor ? -(shake ?: 2) : 0;
  self.layer.transform = CATransform3DMakeTranslation(shake, 0, 0);
}
- (void)finger:(NSEvent *)e down:(BOOL)down {
  const NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
  emu_finger(down, (int)(p.x * EMU_W / self.bounds.size.width), (int)(p.y * EMU_H / self.bounds.size.height));
}
- (void)mouseDown:(NSEvent *)e { [self finger:e down:YES]; }
- (void)mouseDragged:(NSEvent *)e { [self finger:e down:YES]; }
- (void)mouseUp:(NSEvent *)e { [self finger:e down:NO]; }
@end

@interface App : NSObject <NSApplicationDelegate>
- (void)window:(NSString *)to;
@end
@implementation App {
  NSWindow *window;
  Glass *glass;
  NSButton *cable;
  NSSlider *level;
  NSTextField *percent;
  NSImageView *air;
}
- (NSButton *)button:(NSString *)symbol tip:(NSString *)tip act:(SEL)act {
  NSButton *b = [NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:tip] target:self action:act];
  b.bordered = NO, b.toolTip = tip, b.contentTintColor = NSColor.secondaryLabelColor;
  return b;
}
- (void)applicationDidFinishLaunching:(NSNotification *)n {
  const NSRect all = NSMakeRect(0, 0, EMU_W + 2 * EDGE, EMU_H + 2 * EDGE + STRIP);
  window = [[NSWindow alloc] initWithContentRect:all styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
  window.title = @"OrbitWatch", window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
  window.backgroundColor = [NSColor colorWithWhite:0.09 alpha:1];
  glass = [[Glass alloc] initWithFrame:NSMakeRect(EDGE, EDGE + STRIP, EMU_W, EMU_H)];
  cable = [self button:@"cable.connector" tip:@"USB cable" act:@selector(plug)];
  level = [NSSlider sliderWithValue:100 minValue:0 maxValue:100 target:self action:@selector(charge)];
  level.toolTip = @"Battery";
  percent = [NSTextField labelWithString:@""];
  percent.font = [NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightRegular], percent.textColor = NSColor.secondaryLabelColor;
  air = [NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:@"antenna.radiowaves.left.and.right" accessibilityDescription:@"Bluetooth"]];
  air.toolTip = @"Bluetooth";
  NSStackView *row = [NSStackView stackViewWithViews:@[cable, level, percent, air, [self button:@"hand.raised" tip:@"Palm" act:@selector(palm)],
                                                       [self button:@"camera" tip:@"Picture" act:@selector(shot)], [self button:@"arrow.clockwise" tip:@"Restart" act:@selector(again)]]];
  row.spacing = 16, row.frame = NSMakeRect(EDGE, EDGE / 2, EMU_W, STRIP);
  [percent.widthAnchor constraintEqualToConstant:38].active = YES;
  [level.widthAnchor constraintEqualToConstant:150].active = YES;
  [window.contentView addSubview:glass], [window.contentView addSubview:row];
  NSMenu *bar = [NSMenu new], *menu = [NSMenu new];
  NSMenuItem *top = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
  top.submenu = menu;
  [menu addItemWithTitle:@"USB Cable" action:@selector(plug) keyEquivalent:@"u"].target = self;
  [menu addItemWithTitle:@"Palm" action:@selector(palm) keyEquivalent:@"p"].target = self;
  [menu addItemWithTitle:@"Save Picture" action:@selector(shot) keyEquivalent:@"s"].target = self;
  [menu addItemWithTitle:@"Restart" action:@selector(again) keyEquivalent:@"r"].target = self;
  [menu addItem:NSMenuItem.separatorItem];
  [menu addItemWithTitle:@"Quit" action:@selector(terminate:) keyEquivalent:@"q"];
  NSApp.mainMenu = bar;
  [window center], window.frameAutosaveName = @"watch";
  [window makeKeyAndOrderFront:nil], [NSApp activateIgnoringOtherApps:YES];
  [NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical reason:@"the watch runs"];
  NSTimer *t = [NSTimer timerWithTimeInterval:1 / 60.0 target:self selector:@selector(tick) userInfo:nil repeats:YES];
  [NSRunLoop.mainRunLoop addTimer:t forMode:NSRunLoopCommonModes];
}
- (void)tick {
  [CATransaction begin], [CATransaction setDisableActions:YES];
  [glass tick];
  [CATransaction commit];
  const EmuLook k = glass.look;
  NSColor *on = NSColor.systemGreenColor, *off = NSColor.secondaryLabelColor;
  cable.contentTintColor = k.usb ? on : off;
  air.contentTintColor = k.linked ? NSColor.systemBlueColor : k.radio ? off : NSColor.quaternaryLabelColor;
  if (level.integerValue != k.percent) level.integerValue = k.percent;
  NSString *s = [NSString stringWithFormat:@"%d %%", k.percent];
  if (![percent.stringValue isEqualToString:s]) percent.stringValue = s;
}
- (void)plug { emu_usb(!glass.look.usb), [glass refresh]; }
- (void)charge { emu_battery((int)level.integerValue), [glass refresh]; }
- (void)palm { emu_palm(); }
- (void)again { emu_restart(); }
- (void)shot {
  NSDateFormatter *f = [NSDateFormatter new];
  f.dateFormat = @"yyyyMMdd-HHmmss";
  NSString *to = [NSString stringWithFormat:@"%@/Desktop/orbitwatch-%@.png", NSHomeDirectory(), [f stringFromDate:NSDate.date]];
  id picture = glass.layer.contents;
  if (!picture) return;
  NSBitmapImageRep *r = [[NSBitmapImageRep alloc] initWithCGImage:(__bridge CGImageRef)picture];
  [[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:to atomically:YES];
}
- (void)window:(NSString *)to {
  NSView *v = window.contentView;
  CGContextRef c = CGBitmapContextCreate(nullptr, v.bounds.size.width * 2, v.bounds.size.height * 2, 8, 0, window.colorSpace.CGColorSpace, kCGImageAlphaPremultipliedLast);
  CGContextScaleCTM(c, 2, 2);
  CGContextSetFillColorWithColor(c, window.backgroundColor.CGColor), CGContextFillRect(c, v.bounds);
  v.wantsLayer = YES, [v.layer renderInContext:c];
  CGImageRef i = CGBitmapContextCreateImage(c);
  [[[[NSBitmapImageRep alloc] initWithCGImage:i] representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:to atomically:YES];
  CGImageRelease(i), CGContextRelease(c);
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return YES; }
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a { return emu_quit(), NSTerminateNow; }
@end

int main(int c, char **v) {
  @autoreleasepool {
    bool window = true;
    std::string state = std::string(NSHomeDirectory().UTF8String) + "/Library/Application Support/OrbitWatch";
    for (int i = 1; i < c; i++)
      if (!strcmp(v[i], "--no-window")) window = false;
      else if (!strcmp(v[i], "--state") && i + 1 < c) state = v[++i];
    if (!getenv("ORBIT_PYTHON")) setenv("ORBIT_PYTHON", (std::string(NSHomeDirectory().UTF8String) + "/Library/Application Support/OrbitWatch/venv/bin/python").c_str(), 1);
    NSString *radio = [NSBundle.mainBundle pathForResource:@"radio" ofType:@"py"];
    emu_start(state.c_str(), radio ? radio.UTF8String : "");
    std::thread([window] {
      char *line = nullptr;
      size_t cap = 0;
      for (ssize_t n; (n = getline(&line, &cap, stdin)) > 0;) {
        if (line[n - 1] == '\n') line[n - 1] = 0;
        if (window && !strncmp(line, "window ", 7)) {
          NSString *to = @(line + 7);
          dispatch_async(dispatch_get_main_queue(), ^{ [(App *)NSApp.delegate window:to]; });
        } else if (*line) emu_order(line);
      }
      if (!window) emu_quit();
    }).detach();
    if (!window)
      for (;;) pause();
    [NSApplication sharedApplication];
    NSApp.activationPolicy = NSApplicationActivationPolicyRegular;
    App *a = [App new];
    NSApp.delegate = a;
    [NSApp run];
  }
}
