/*
* Viry3D
* Copyright 2014-2019 by Stack - stackos@qq.com
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
*     http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/

#import "AppDelegate.h"
#import "ViewController.h"

@implementation AppDelegate {
    NSWindow* m_window;
}

- (void)applicationDidFinishLaunching:(NSNotification*)aNotification {
    // Insert code here to initialize your application
    
    const char* name = "Viry3D";
    NSRect content_rect = NSMakeRect(0, 0, 1280, 720);
    
    int style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;

    //  initWithContentRect: expects a *content* rect, so pass it directly.
    //  Passing frameRectForContentRect: here made the content area taller than
    //  requested by the title bar height, leaving the view and the Metal drawable
    //  out of step.
    NSWindow* window = [[NSWindow alloc] initWithContentRect:content_rect styleMask:style backing:NSBackingStoreBuffered defer:TRUE];
    window.title = [NSString stringWithUTF8String:name];
    [window makeKeyAndOrderFront:nil];
    window.delegate = self;
    [window center];
    
    ViewController* view_controller = [[ViewController alloc] init];
    [view_controller setWindow:window];
    window.contentViewController = view_controller;
    [view_controller release];
    
    m_window = window;
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return TRUE;
}

- (void)applicationWillTerminate:(NSNotification*)aNotification {
    // Insert code here to tear down your application
}

- (NSSize)windowWillResize:(NSWindow*)window toSize:(NSSize)frameSize {
    // resize
    CGSize size = [window contentRectForFrameRect:NSMakeRect(0, 0, frameSize.width, frameSize.height)].size;
    float scale = window.backingScaleFactor;
    int window_width = size.width * scale;
    int window_height = size.height * scale;
    
    [(ViewController*) window.contentViewController onResize:window_width :window_height];
    return frameSize;
}

- (void)quit {
    [m_window close];
}

@end
