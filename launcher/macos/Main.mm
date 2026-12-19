#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>

#include "launcher/Platform.hpp"
#include "launcher/Screen.hpp"
#include "rendering/ui/Canvas.hpp"
#include "rendering/ui/Icons.hpp"
#include "rendering/ui/Language.hpp"
#include "rendering/ui/Preferences.hpp"

#include <imgui.h>
#include <imgui_impl_metal.h>

#include <algorithm>
#include <cfloat>

using namespace cortisol;

@interface LauncherWindow : NSWindow
@end

@implementation LauncherWindow
- (BOOL)canBecomeKeyWindow {
    return YES;
}
- (BOOL)canBecomeMainWindow {
    return YES;
}
@end

@interface LauncherView : MTKView
@end

@implementation LauncherView {
    id<MTLCommandQueue> _queue;
    CFTimeInterval _last_frame;
}

- (instancetype)initWithFrame:(NSRect)frame device:(id<MTLDevice>)device {
    self = [super initWithFrame:frame device:device];
    if (self != nil) {
        _queue = [device newCommandQueue];
        self.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
        self.clearColor = MTLClearColorMake(0.1, 0.098, 0.1, 1.0);
        self.preferredFramesPerSecond = 60;
        [self addTrackingArea:[[NSTrackingArea alloc]
                                  initWithRect:NSZeroRect
                                       options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                                       NSTrackingActiveAlways | NSTrackingInVisibleRect
                                         owner:self
                                      userInfo:nil]];
    }
    return self;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    return YES;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (void)updateMouse:(NSEvent*)event {
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    ImGui::GetIO().AddMousePosEvent(static_cast<float>(point.x), static_cast<float>(self.bounds.size.height - point.y));
}

- (void)mouseMoved:(NSEvent*)event {
    [self updateMouse:event];
}
- (void)mouseDragged:(NSEvent*)event {
    [self updateMouse:event];
}
- (void)rightMouseDragged:(NSEvent*)event {
    [self updateMouse:event];
}
- (void)mouseExited:(NSEvent*)event {
    ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
}

- (void)mouseDown:(NSEvent*)event {
    [self updateMouse:event];
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
}
- (void)mouseUp:(NSEvent*)event {
    [self updateMouse:event];
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
}
- (void)rightMouseDown:(NSEvent*)event {
    [self updateMouse:event];
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, true);
}
- (void)rightMouseUp:(NSEvent*)event {
    [self updateMouse:event];
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, false);
}
- (void)scrollWheel:(NSEvent*)event {
    ImGui::GetIO().AddMouseWheelEvent(static_cast<float>(event.scrollingDeltaX) * 0.1F,
                                      static_cast<float>(event.scrollingDeltaY) * 0.1F);
}

- (void)drawRect:(NSRect)rect {
    ImGuiIO& io = ImGui::GetIO();
    const CGFloat scale = self.window != nil ? self.window.backingScaleFactor : 1.0;
    io.DisplaySize = ImVec2(static_cast<float>(self.bounds.size.width), static_cast<float>(self.bounds.size.height));
    io.DisplayFramebufferScale = ImVec2(static_cast<float>(scale), static_cast<float>(scale));
    const CFTimeInterval now = CACurrentMediaTime();
    io.DeltaTime = _last_frame > 0.0 ? std::max(static_cast<float>(now - _last_frame), 1.0F / 1000.0F) : 1.0F / 60.0F;
    _last_frame = now;

    MTLRenderPassDescriptor* pass = self.currentRenderPassDescriptor;
    if (pass == nil) {
        return;
    }
    id<MTLCommandBuffer> commands = [_queue commandBuffer];
    ImGui_ImplMetal_NewFrame(pass);
    ImGui::NewFrame();
    launcher::screen::render();
    ImGui::Render();

    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), commands, encoder);
    [encoder endEncoding];
    [commands presentDrawable:self.currentDrawable];
    [commands commit];
}

@end

@interface LauncherDelegate : NSObject <NSApplicationDelegate>
@end

@implementation LauncherDelegate {
    LauncherWindow* _window;
}

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (device == nil) {
        NSAlert* alert = [[NSAlert alloc] init];
        alert.messageText = @"Could not start Metal.";
        [alert runModal];
        [NSApp terminate:nil];
        return;
    }

    if (NSString* icon = [NSBundle.mainBundle pathForResource:@"icon" ofType:@"png"]) {
        NSApp.applicationIconImage = [[NSImage alloc] initWithContentsOfFile:icon];
    }

    constexpr CGFloat scale = 1.6;
    const NSRect frame = NSMakeRect(0, 0, launcher::screen::size.x * scale, launcher::screen::size.y * scale);
    _window = [[LauncherWindow alloc] initWithContentRect:frame
                                                styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskMiniaturizable
                                                  backing:NSBackingStoreBuffered
                                                    defer:NO];
    _window.title = @"Cortisol";
    _window.opaque = YES;
    _window.backgroundColor = [NSColor colorWithSRGBRed:0.1 green:0.098 blue:0.1 alpha:1.0];
    _window.hasShadow = YES;
    _window.acceptsMouseMovedEvents = YES;
    _window.releasedWhenClosed = NO;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    rendering::ui::canvas::load_fonts(io.Fonts);
    rendering::ui::icons::load(io.Fonts);
    rendering::ui::preferences::load();
    rendering::ui::language::load();
    ImGui_ImplMetal_Init(device);

    LauncherView* view = [[LauncherView alloc] initWithFrame:frame device:device];
    _window.contentView = view;
    [_window makeFirstResponder:view];
    [_window center];

    launcher::platform::attach((__bridge void*)_window);
    launcher::screen::init();
    [_window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
    return YES;
}

- (void)applicationWillTerminate:(NSNotification*)notification {
    ImGui_ImplMetal_Shutdown();
    ImGui::DestroyContext();
}

@end

int main() {
    @autoreleasepool {
        NSApplication* app = NSApplication.sharedApplication;
        app.activationPolicy = NSApplicationActivationPolicyRegular;
        LauncherDelegate* delegate = [[LauncherDelegate alloc] init];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
