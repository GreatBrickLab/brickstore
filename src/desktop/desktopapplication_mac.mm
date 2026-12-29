#import <Cocoa/Cocoa.h>
#include "common/config.h"

bool hasMacThemes()
{
    if (__builtin_available(macOS 10.14, *))
        return true;
    else
        return false;
}

Config::UITheme currentMacTheme()
{
    Config::UITheme theme = Config::UITheme::SystemDefault;

    if (__builtin_available(macOS 10.14, *)) {
        auto appearance = [NSApp.effectiveAppearance
                bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
        if ([appearance isEqualToString:NSAppearanceNameDarkAqua])
            theme = Config::UITheme::Dark;
        else if ([appearance isEqualToString:NSAppearanceNameAqua])
            theme = Config::UITheme::Light;
    }
    return theme;
}

void setCurrentMacTheme(Config::UITheme theme)
{
    if (__builtin_available(macOS 10.14, *)) {
       NSAppearance *appearance = nil;
       switch (theme) {
       case Config::UITheme::Dark:
           appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
           break;
       case Config::UITheme::Light:
           appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
           break;
       default:
           break;
       }

       [NSApp setAppearance:appearance];
    }
}

void removeUnneededMacMenuItems()
{
    // from https://forum.qt.io/topic/60623/qt-5-4-2-os-x-10-11-el-capitan-how-to-remove-the-enter-full-screen-menu-item

    [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"NSDisabledDictationMenuItem"];
    [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"NSDisabledCharacterPaletteMenuItem"];

#ifdef AVAILABLE_MAC_OS_X_VERSION_10_12_AND_LATER
    if ([NSWindow respondsToSelector:@selector(allowsAutomaticWindowTabbing)])
        NSWindow.allowsAutomaticWindowTabbing = NO;
#endif
    [[NSUserDefaults standardUserDefaults] setBool:NO forKey:@"NSFullScreenMenuItemEverywhere"];
}


#include <QWidget>
#include <QGuiApplication>
#include <functional>

#if __has_feature(objc_arc)
#define BS_PIN_RELEASE(x)
#define BS_PIN_PTR __strong
#else
#define BS_PIN_RELEASE(x) [(x) release]
#define BS_PIN_PTR
#endif

struct CockpitMacDockPin;

@interface CockpitMacDockPinTarget : NSObject {
@public
    std::function<void()> callback;
}
- (void)pinClicked:(id)sender;
@end

@implementation CockpitMacDockPinTarget
- (void)pinClicked:(id)sender
{
    Q_UNUSED(sender);
    if (callback)
        callback();
}
@end

struct CockpitMacDockPin {
    NSTitlebarAccessoryViewController *accessory = nil;
    CockpitMacDockPinTarget *target = nil;
    NSButton *button = nil;
    NSWindow *window = nil; // identity only; not retained
};

void *cockpitMacInstallDockPin(QWidget *dock, std::function<void()> toggle)
{
    if (!dock || !dock->windowHandle())
        return nullptr;
    NSView *view = reinterpret_cast<NSView *>(dock->winId());
    NSWindow *window = view ? [view window] : nil;
    if (!window || !(window.styleMask & NSWindowStyleMaskTitled))
        return nullptr; // docked or untitled windows have no title bar for accessories

    auto *pin = new CockpitMacDockPin;
    pin->window = window;
    pin->target = [[CockpitMacDockPinTarget alloc] init];
    pin->target->callback = std::move(toggle);

    NSView *container = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 30, 22)];
    pin->button = [[NSButton alloc] initWithFrame:NSMakeRect(2, 0, 24, 22)];
    [pin->button setBordered:NO];
    [pin->button setButtonType:NSButtonTypeMomentaryChange];
    [pin->button setTarget:pin->target];
    [pin->button setAction:@selector(pinClicked:)];
    NSString *tip = @"Don't snap: float freely without docking";
    [pin->button setToolTip:tip];
    [pin->button setAccessibilityLabel:tip];
    [container addSubview:pin->button];

    pin->accessory = [[NSTitlebarAccessoryViewController alloc] init];
    [pin->accessory setLayoutAttribute:NSLayoutAttributeRight];
    [pin->accessory setView:container];
    @try {
        [window addTitlebarAccessoryViewController:pin->accessory];
    } @catch (NSException *e) {
        BS_PIN_RELEASE(container);
        BS_PIN_RELEASE(pin->button);
        BS_PIN_RELEASE(pin->accessory);
        BS_PIN_RELEASE(pin->target);
        delete pin;
        return nullptr;
    }
    BS_PIN_RELEASE(container);
    return pin;
}

void cockpitMacUpdateDockPin(void *handle, bool pinned)
{
    auto *pin = static_cast<CockpitMacDockPin *>(handle);
    if (!pin)
        return;
    NSImage *image = nil;
    if (@available(macOS 11.0, *)) {
        image = [NSImage imageWithSystemSymbolName:(pinned ? @"pin.fill" : @"pin")
                         accessibilityDescription:@"Don't snap: float freely without docking"];
    }
    if (image) {
        [pin->button setImage:image];
        [pin->button setImagePosition:NSImageOnly];
        [pin->button setTitle:@""];
    } else {
        [pin->button setTitle:@"Pin"];
    }
    if (@available(macOS 10.14, *)) {
        [pin->button setContentTintColor:(pinned ? [NSColor systemGreenColor] : nil)];
    }
}

bool cockpitMacDockPinMatches(void *handle, QWidget *dock)
{
    auto *pin = static_cast<CockpitMacDockPin *>(handle);
    if (!pin || !dock || !dock->windowHandle())
        return false;
    NSView *view = reinterpret_cast<NSView *>(dock->winId());
    NSWindow *window = view ? [view window] : nil;
    if (!window || window != pin->window || !(window.styleMask & NSWindowStyleMaskTitled))
        return false;
    @try {
        return [[window titlebarAccessoryViewControllers] containsObject:pin->accessory];
    } @catch (NSException *e) {
        return false;
    }
}

void cockpitMacRemoveDockPin(void *handle)
{
    auto *pin = static_cast<CockpitMacDockPin *>(handle);
    if (!pin)
        return;
    pin->target->callback = nullptr;
    [pin->button setTarget:nil];
    // The owning window may already have been destroyed or re-docked (no title bar).
    // Asking a window without a title bar for its accessories raises an NSException.
    for (NSWindow *window in [NSApp windows]) {
        if (!(window.styleMask & NSWindowStyleMaskTitled))
            continue;
        @try {
            NSUInteger index = [[window titlebarAccessoryViewControllers] indexOfObject:pin->accessory];
            if (index != NSNotFound) {
                [window removeTitlebarAccessoryViewControllerAtIndex:index];
                break;
            }
        } @catch (NSException *e) {
            continue;
        }
    }
    BS_PIN_RELEASE(pin->button);
    BS_PIN_RELEASE(pin->accessory);
    BS_PIN_RELEASE(pin->target);
    delete pin;
}

#undef BS_PIN_RELEASE
#undef BS_PIN_PTR

#import <CoreImage/CoreImage.h>
#include <QBuffer>
#include <QImage>
#include <dlfcn.h>

// Apple's built-in detector supplies QR reading; the portable decoder reads 1D barcodes.
QString brickStoreDecodeMacQr(const QImage &image)
{
    if (image.isNull())
        return { };
    static void *coreImage = dlopen("/System/Library/Frameworks/CoreImage.framework/CoreImage", RTLD_LAZY | RTLD_LOCAL);
    if (!coreImage)
        return { };
    @autoreleasepool {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        if (!image.save(&buffer, "PNG"))
            return { };
        NSData *data = [NSData dataWithBytes:png.constData() length:NSUInteger(png.size())];
        Class imageClass = NSClassFromString(@"CIImage");
        Class detectorClass = NSClassFromString(@"CIDetector");
        if (!imageClass || !detectorClass)
            return { };
        id ci = [[imageClass alloc] initWithData:data];
        id detector = [detectorClass detectorOfType:@"CIDetectorTypeQRCode" context:nil options:nil];
        QString result;
        NSArray *features = ci && detector ? [detector featuresInImage:ci] : nil;
        for (id feature in features) {
            SEL selector = NSSelectorFromString(@"messageString");
            if ([feature respondsToSelector:selector]) {
                NSString *message = [feature valueForKey:@"messageString"];
                if (message.length) {
                    result = QString::fromNSString(message);
                    break;
                }
            }
        }
#if !__has_feature(objc_arc)
        [ci release];
#endif
        return result;
    }
}

bool brickStoreMacReduceMotion()
{
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}
