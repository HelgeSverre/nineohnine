// The macOS side of FileDrag.hpp.
//
// The drag source is a class that this file makes at run time. Its name
// contains an address of this binary, because a host can load the VST3, the
// CLAP and the Audio Unit of the plugin together, and two Objective-C
// classes must not have the same name.

#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

#include <cstdio>

#include "FileDrag.hpp"

namespace {

NSDragOperation sourceOperationMask(id, SEL, NSDraggingSession*,
                                    NSDraggingContext) {
    return NSDragOperationCopy;
}

id dragSource() {
    static id source = nil;
    if (source == nil) {
        char name[64];
        std::snprintf(name, sizeof(name), "NineOhNineDragSource_%p",
                      static_cast<void*>(&source));
        Class cls = objc_allocateClassPair([NSObject class], name, 0);
        if (cls == Nil)
            return nil;
        class_addMethod(
            cls,
            @selector(draggingSession:sourceOperationMaskForDraggingContext:),
            reinterpret_cast<IMP>(sourceOperationMask), "Q@:@q");
        class_addProtocol(cls, @protocol(NSDraggingSource));
        objc_registerClassPair(cls);
        // One object for the life of the process.
        source = [[cls alloc] init];
    }
    return source;
}

NSString* fileName(const char* const name) {
    NSString* const string =
        name != nullptr ? [NSString stringWithUTF8String:name] : nil;
    return string != nil && [string length] > 0 ? string : @"pattern.mid";
}

} // namespace

namespace nineohnine::ui {

bool dragFile(const std::uintptr_t nativeView, const char* const name,
              const std::uint8_t* const data, const std::size_t size) {
    @autoreleasepool {
        NSView* const view = reinterpret_cast<NSView*>(nativeView);
        NSEvent* const event = [NSApp currentEvent];
        if (view == nil || event == nil || data == nullptr || size == 0)
            return false;
        if ([event type] != NSEventTypeLeftMouseDown &&
            [event type] != NSEventTypeLeftMouseDragged)
            return false;
        id const source = dragSource();
        if (source == nil)
            return false;

        NSString* const folder = [NSTemporaryDirectory()
            stringByAppendingPathComponent:@"NineOhNine"];
        if (![[NSFileManager defaultManager] createDirectoryAtPath:folder
                                       withIntermediateDirectories:YES
                                                        attributes:nil
                                                             error:nil])
            return false;
        NSString* const path =
            [folder stringByAppendingPathComponent:fileName(name)];
        NSData* const bytes = [NSData dataWithBytes:data length:size];
        if (![bytes writeToFile:path atomically:YES])
            return false;

        NSURL* const url = [NSURL fileURLWithPath:path];
        NSDraggingItem* const item =
            [[[NSDraggingItem alloc] initWithPasteboardWriter:url] autorelease];
        NSImage* const icon = [[NSWorkspace sharedWorkspace] iconForFile:path];
        const NSPoint at = [view convertPoint:[event locationInWindow]
                                     fromView:nil];
        [item setDraggingFrame:NSMakeRect(at.x - 16.0, at.y - 16.0, 32.0, 32.0)
                      contents:icon];
        [view beginDraggingSessionWithItems:@[item] event:event source:source];
        return true;
    }
}

bool saveFile(const std::uintptr_t nativeView, const char* const name,
              const std::uint8_t* const data, const std::size_t size) {
    @autoreleasepool {
        NSView* const view = reinterpret_cast<NSView*>(nativeView);
        if (view == nil || [view window] == nil || data == nullptr ||
            size == 0)
            return false;
        NSData* const bytes = [NSData dataWithBytes:data length:size];
        NSSavePanel* const panel = [NSSavePanel savePanel];
        [panel setNameFieldStringValue:fileName(name)];
        [panel setCanCreateDirectories:YES];
        [panel beginSheetModalForWindow:[view window]
                      completionHandler:^(const NSModalResponse response) {
                          if (response == NSModalResponseOK &&
                              [panel URL] != nil)
                              [bytes writeToURL:[panel URL] atomically:YES];
                      }];
        return true;
    }
}

bool displaySize(const std::uintptr_t nativeView, float& width,
                 float& height) {
    @autoreleasepool {
        NSView* const view = reinterpret_cast<NSView*>(nativeView);
        NSScreen* screen = view != nil ? [[view window] screen] : nil;
        if (screen == nil)
            screen = [NSScreen mainScreen];
        if (screen == nil)
            return false;
        const NSRect frame = [screen visibleFrame];
        width = static_cast<float>(frame.size.width);
        height = static_cast<float>(frame.size.height);
        return width > 0.0f && height > 0.0f;
    }
}

} // namespace nineohnine::ui
