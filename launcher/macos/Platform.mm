#import <AppKit/AppKit.h>

#include "launcher/Platform.hpp"

#include <imgui.h>

namespace cortisol::launcher::platform {
namespace {

NSWindow* window = nil;

}

void attach(void* native_window) {
    window = (__bridge NSWindow*)native_window;
}

std::filesystem::path bundled_dll() {
    @autoreleasepool {
        return std::filesystem::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation) / "Cortisol.dll";
    }
}

void start_window_drag() {
    NSEvent* event = NSApp.currentEvent;
    if (window == nil || event == nil ||
        (event.type != NSEventTypeLeftMouseDown && event.type != NSEventTypeLeftMouseDragged)) {
        return;
    }
    [window performWindowDragWithEvent:event];
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
}

void close_window() {
    [NSApp terminate:nil];
}

}
