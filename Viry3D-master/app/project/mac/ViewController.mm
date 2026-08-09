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

#import "ViewController.h"
#include "Engine.h"
#include "Input.h"
#include "container/List.h"
#include <QuartzCore/QuartzCore.h>

using namespace Viry3D;

extern Vector<Touch> g_input_touches;
extern List<Touch> g_input_touch_buffer;
extern bool g_key_down[(int) KeyCode::COUNT];
extern bool g_key[(int) KeyCode::COUNT];
extern bool g_key_up[(int) KeyCode::COUNT];
extern bool g_mouse_button_down[3];
extern bool g_mouse_button_up[3];
extern Vector3 g_mouse_position;
extern bool g_mouse_button_held[3];
extern float g_mouse_scroll_wheel;
extern float g_gesture_pan_x;
extern float g_gesture_pan_y;
extern float g_gesture_magnify;

struct MouseEvent
{
    Vector2 position;
    float time;
};

static bool g_mouse_down = false;

static int MacKeyCodeToViry3D(unsigned short keyCode) {
    switch (keyCode) {
        case 0x00: return (int) KeyCode::A;
        case 0x01: return (int) KeyCode::S;
        case 0x02: return (int) KeyCode::D;
        case 0x03: return (int) KeyCode::F;
        case 0x04: return (int) KeyCode::H;
        case 0x05: return (int) KeyCode::G;
        case 0x06: return (int) KeyCode::Z;
        case 0x07: return (int) KeyCode::X;
        case 0x08: return (int) KeyCode::C;
        case 0x09: return (int) KeyCode::V;
        case 0x0B: return (int) KeyCode::B;
        case 0x0C: return (int) KeyCode::Q;
        case 0x0D: return (int) KeyCode::W;
        case 0x0E: return (int) KeyCode::E;
        case 0x0F: return (int) KeyCode::R;
        case 0x10: return (int) KeyCode::Y;
        case 0x11: return (int) KeyCode::T;
        case 0x12: return (int) KeyCode::Alpha1;
        case 0x13: return (int) KeyCode::Alpha2;
        case 0x14: return (int) KeyCode::Alpha3;
        case 0x15: return (int) KeyCode::Alpha4;
        case 0x16: return (int) KeyCode::Alpha6;
        case 0x17: return (int) KeyCode::Alpha5;
        case 0x19: return (int) KeyCode::Alpha9;
        case 0x1A: return (int) KeyCode::Alpha7;
        case 0x1C: return (int) KeyCode::Alpha8;
        case 0x18: return (int) KeyCode::Equals;
        case 0x1B: return (int) KeyCode::Minus;
        case 0x1D: return (int) KeyCode::Alpha0;
        case 0x1F: return (int) KeyCode::O;
        case 0x20: return (int) KeyCode::U;
        case 0x22: return (int) KeyCode::I;
        case 0x23: return (int) KeyCode::P;
        case 0x24: return (int) KeyCode::Return;
        case 0x25: return (int) KeyCode::L;
        case 0x26: return (int) KeyCode::J;
        case 0x28: return (int) KeyCode::K;
        case 0x2C: return (int) KeyCode::Slash;
        case 0x2D: return (int) KeyCode::N;
        case 0x2E: return (int) KeyCode::M;
        case 0x30: return (int) KeyCode::Tab;
        case 0x31: return (int) KeyCode::Space;
        case 0x33: return (int) KeyCode::Backspace;
        case 0x35: return (int) KeyCode::Escape;
        case 0x41: return (int) KeyCode::KeypadPeriod;
        case 0x43: return (int) KeyCode::KeypadMultiply;
        case 0x45: return (int) KeyCode::KeypadPlus;
        case 0x4B: return (int) KeyCode::KeypadDivide;
        case 0x4C: return (int) KeyCode::KeypadEnter;
        case 0x4E: return (int) KeyCode::KeypadMinus;
        case 0x51: return (int) KeyCode::KeypadEquals;
        case 0x52: return (int) KeyCode::Keypad0;
        case 0x53: return (int) KeyCode::Keypad1;
        case 0x54: return (int) KeyCode::Keypad2;
        case 0x55: return (int) KeyCode::Keypad3;
        case 0x56: return (int) KeyCode::Keypad4;
        case 0x57: return (int) KeyCode::Keypad5;
        case 0x58: return (int) KeyCode::Keypad6;
        case 0x59: return (int) KeyCode::Keypad7;
        case 0x5B: return (int) KeyCode::Keypad8;
        case 0x5C: return (int) KeyCode::Keypad9;
        case 0x7B: return (int) KeyCode::LeftArrow;
        case 0x7C: return (int) KeyCode::RightArrow;
        case 0x7D: return (int) KeyCode::DownArrow;
        case 0x7E: return (int) KeyCode::UpArrow;
        case 0x75: return (int) KeyCode::Delete;
        case 0x7A: return (int) KeyCode::F1;
        case 0x78: return (int) KeyCode::F2;
        case 0x63: return (int) KeyCode::F3;
        case 0x76: return (int) KeyCode::F4;
        case 0x60: return (int) KeyCode::F5;
        case 0x61: return (int) KeyCode::F6;
        case 0x62: return (int) KeyCode::F7;
        case 0x64: return (int) KeyCode::F8;
        case 0x65: return (int) KeyCode::F9;
        case 0x6D: return (int) KeyCode::F10;
        case 0x67: return (int) KeyCode::F11;
        case 0x6F: return (int) KeyCode::F12;
        default: return -1;
    }
}

@interface GameView : NSView
@end

@implementation GameView

- (BOOL)acceptsFirstResponder {
    return YES;
}

// respond to the click that activates the window instead of swallowing it —
// otherwise the first click/drag after switching apps never reaches the UI
- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    return YES;
}

- (void)keyDown:(NSEvent*)event {
    int key = MacKeyCodeToViry3D([event keyCode]);
    if (key >= 0 && !g_key[key]) {
        g_key_down[key] = true;
        g_key[key] = true;
    }
}

- (void)keyUp:(NSEvent*)event {
    int key = MacKeyCodeToViry3D([event keyCode]);
    if (key >= 0) {
        g_key_up[key] = true;
        g_key[key] = false;
    }
}

- (void)flagsChanged:(NSEvent*)event {
    unsigned int flags = [event modifierFlags] & NSEventModifierFlagDeviceIndependentFlagsMask;

    bool ctrl = flags & NSEventModifierFlagControl;
    bool shift = flags & NSEventModifierFlagShift;
    bool alt = flags & NSEventModifierFlagOption;

    if (ctrl) {
        if (!g_key[(int) KeyCode::LeftControl]) {
            g_key_down[(int) KeyCode::LeftControl] = true;
            g_key[(int) KeyCode::LeftControl] = true;
        }
    } else {
        if (g_key[(int) KeyCode::LeftControl]) {
            g_key_up[(int) KeyCode::LeftControl] = true;
            g_key[(int) KeyCode::LeftControl] = false;
        }
    }

    if (shift) {
        if (!g_key[(int) KeyCode::LeftShift]) {
            g_key_down[(int) KeyCode::LeftShift] = true;
            g_key[(int) KeyCode::LeftShift] = true;
        }
    } else {
        if (g_key[(int) KeyCode::LeftShift]) {
            g_key_up[(int) KeyCode::LeftShift] = true;
            g_key[(int) KeyCode::LeftShift] = false;
        }
    }

    if (alt) {
        if (!g_key[(int) KeyCode::LeftAlt]) {
            g_key_down[(int) KeyCode::LeftAlt] = true;
            g_key[(int) KeyCode::LeftAlt] = true;
        }
    } else {
        if (g_key[(int) KeyCode::LeftAlt]) {
            g_key_up[(int) KeyCode::LeftAlt] = true;
            g_key[(int) KeyCode::LeftAlt] = false;
        }
    }
}

- (void)scrollWheel:(NSEvent*)event {
    // keep the pointer position fresh from gesture events too: hover state
    // decides whether a gesture scrolls the panel or moves the scene
    float scale = (float) self.window.backingScaleFactor;
    g_mouse_position.x = (float) [event locationInWindow].x * scale;
    g_mouse_position.y = (float) [event locationInWindow].y * scale;
#if MAC_OS_X_VERSION_MAX_ALLOWED >= 1070
    if (floor(NSAppKitVersionNumber) > NSAppKitVersionNumber10_6)
    {
        if ([event hasPreciseScrollingDeltas])
        {
            // trackpad two-finger scroll: precise deltas in points -> pan the
            // scene (in pixels to match the touch coordinate space; Y is
            // flipped so the model follows the fingers)
            g_gesture_pan_x += (float) [event scrollingDeltaX] * scale;
            g_gesture_pan_y -= (float) [event scrollingDeltaY] * scale;
            return;
        }
        float wheel_dy = (float) [event scrollingDeltaY];
        g_mouse_scroll_wheel = wheel_dy * 0.1f;
        return;
    }
#endif
    g_mouse_scroll_wheel = (float) [event deltaY] * 0.1f;
}

- (void)magnifyWithEvent:(NSEvent*)event {
    // trackpad pinch: magnification fraction per event -> zoom the scene
    g_gesture_magnify += (float) [event magnification];
}

@end

@interface FrameHandler : NSObject

- (void)setViewController:(ViewController*)vc;

@end

@implementation FrameHandler {
    ViewController* m_vc;
}

- (void)setViewController:(ViewController*)vc {
    m_vc = vc;
}

- (void)drawFrame {
    [m_vc drawFrame];
}

@end

@implementation ViewController {
    NSWindow* m_window;
    Engine* m_engine;
    NSTimer* m_timer;
    FrameHandler* m_frame_handler;
    int m_target_width;
    int m_target_height;
}

- (void)setWindow:(NSWindow*)window {
    m_window = window;
}

- (void)loadView {
    //  contentLayoutRect is already in content coordinates; running it back
    //  through contentRectForFrameRect: subtracts the title bar a second time
    //  and yields a view smaller than the window, so the engine renders at one
    //  size while the drawable is another.
    CGSize size = m_window.contentLayoutRect.size;
    float scale = m_window.backingScaleFactor;
    int window_width = size.width * scale;
    int window_height = size.height * scale;
    
    GameView* view = [[GameView alloc] initWithFrame:NSMakeRect(0, 0, size.width, size.height)];
    self.view = view;
    
    void* window = nullptr;
#if VR_USE_METAL
    [view setWantsLayer:YES];
    CAMetalLayer* layer = [CAMetalLayer layer];
    layer.frame = view.bounds;
    //  contentsScale must match the backing scale, otherwise AppKit keeps
    //  resizing drawableSize behind our back and the drawable row stride stops
    //  matching what the engine renders, which shears the image diagonally.
    layer.contentsScale = scale;
    layer.drawableSize = CGSizeMake(window_width, window_height);
    layer.opaque = YES;
    [view setLayer:layer];
    window = (__bridge void*) layer;
#else
    view.wantsBestResolutionOpenGLSurface = YES;
    window = (__bridge void*) view;
#endif
    
    m_engine = Engine::Create(window, window_width, window_height);

    [m_window makeFirstResponder:view];
    // deliver mouse-moved events without a button held, so hover state (and
    // therefore which side owns a gesture: panel vs scene) is always fresh
    [m_window setAcceptsMouseMovedEvents:YES];

    m_frame_handler = [FrameHandler new];
    [m_frame_handler setViewController:self];
    m_timer = [NSTimer timerWithTimeInterval:1.0f / 60 target:m_frame_handler selector:@selector(drawFrame) userInfo:nil repeats:YES];
    [[NSRunLoop currentRunLoop] addTimer:m_timer forMode:NSDefaultRunLoopMode];
    
    m_target_width = window_width;
    m_target_height = window_height;
}

- (void)dealloc {
    [m_timer invalidate];
    m_timer = nil;
    [m_frame_handler release];
    m_frame_handler = nil;
    Engine::Destroy(&m_engine);
    
#ifndef NDEBUG
    int alloc_size = Memory::GetAllocSize();
    int new_size = Memory::GetNewSize();
    assert(alloc_size == 0);
    assert(new_size == 0);
#endif
    
    [super dealloc];
}

- (void)onResize:(int)width :(int)height {
    m_target_width = width;
    m_target_height = height;
    
#if VR_USE_METAL
    CAMetalLayer* layer = (CAMetalLayer*) self.view.layer;
    layer.frame = self.view.bounds;
    layer.contentsScale = m_window.backingScaleFactor;
    layer.drawableSize = CGSizeMake(m_target_width, m_target_height);
#endif
}

- (void)drawFrame {
    int target_width = m_target_width;
    int target_height = m_target_height;
#if VR_USE_METAL
    //  The Retina backing scale is not reliable at loadView time (the window is
    //  not on screen yet), and it changes when the window moves between screens.
    //  CAMetalLayer keeps drawableSize in sync with bounds * contentsScale, so
    //  trust it over the cached target and resize the engine when they diverge.
    CAMetalLayer* layer = (CAMetalLayer*) self.view.layer;
    target_width = (int) layer.drawableSize.width;
    target_height = (int) layer.drawableSize.height;
#endif

    if (target_width > 0 && target_height > 0 &&
        (target_width != m_engine->GetWidth() || target_height != m_engine->GetHeight())) {
        void* window = nullptr;
#if VR_USE_METAL
        window = (__bridge void*) self.view.layer;
#else
        window = (__bridge void*) self.view;
#endif

        m_engine->OnResize(window, target_width, target_height);
    }

    m_engine->Execute();
}

- (void)onMouseDown:(const MouseEvent*)e {
    if (!g_mouse_down) {
        Touch t;
        t.deltaPosition = Vector2(0, 0);
        t.deltaTime = 0;
        t.fingerId = 0;
        t.phase = TouchPhase::Began;
        t.position = e->position;
        t.tapCount = 1;
        t.time = e->time;
        
        if (!g_input_touches.Empty()) {
            g_input_touch_buffer.AddLast(t);
        } else {
            g_input_touches.Add(t);
        }
        
        g_mouse_down = true;
    }
    
    g_mouse_button_down[0] = true;
    g_mouse_position.x = e->position.x;
    g_mouse_position.y = e->position.y;
    g_mouse_button_held[0] = true;
}

- (void)onMouseUp:(const MouseEvent*)e {
    if (g_mouse_down) {
        Touch t;
        t.deltaPosition = Vector2(0, 0);
        t.deltaTime = 0;
        t.fingerId = 0;
        t.phase = TouchPhase::Ended;
        t.position = e->position;
        t.tapCount = 1;
        t.time = e->time;
        
        if (!g_input_touches.Empty()) {
            g_input_touch_buffer.AddLast(t);
        } else {
            g_input_touches.Add(t);
        }
        
        g_mouse_down = false;
    }
    
    g_mouse_button_up[0] = true;
    g_mouse_position.x = e->position.x;
    g_mouse_position.y = e->position.y;
    g_mouse_button_held[0] = false;
}

- (void)onMouseMove:(const MouseEvent*)e {
    g_mouse_position.x = e->position.x;
    g_mouse_position.y = e->position.y;
}

- (void)onMouseDrag:(const MouseEvent*)e {
    if (g_mouse_down) {
        Touch t;
        t.deltaPosition = Vector2(0, 0);
        t.deltaTime = 0;
        t.fingerId = 0;
        t.phase = TouchPhase::Moved;
        t.position = e->position;
        t.tapCount = 1;
        t.time = e->time;
        
        if (!g_input_touches.Empty()) {
            if (g_input_touch_buffer.Empty()) {
                g_input_touch_buffer.AddLast(t);
            } else {
                if (g_input_touch_buffer.Last().phase == TouchPhase::Moved) {
                    g_input_touch_buffer.Last() = t;
                } else {
                    g_input_touch_buffer.AddLast(t);
                }
            }
        } else {
            g_input_touches.Add(t);
        }
    }
    
    g_mouse_position.x = e->position.x;
    g_mouse_position.y = e->position.y;
}

- (void)mouseDown:(NSEvent*)event {
    float scale = m_window.backingScaleFactor;
    float x = [event locationInWindow].x * scale;
    float y = [event locationInWindow].y * scale;
    
    MouseEvent e;
    e.position = Vector2(x, y);
    e.time = [event timestamp];
    
    [self onMouseDown:&e];
}

- (void)mouseUp:(NSEvent*)event {
    float scale = m_window.backingScaleFactor;
    float x = [event locationInWindow].x * scale;
    float y = [event locationInWindow].y * scale;
    
    MouseEvent e;
    e.position = Vector2(x, y);
    e.time = [event timestamp];
    
    [self onMouseUp:&e];
}

- (void)mouseMoved:(NSEvent*)event {
    float scale = m_window.backingScaleFactor;
    float x = [event locationInWindow].x * scale;
    float y = [event locationInWindow].y * scale;
    
    MouseEvent e;
    e.position = Vector2(x, y);
    e.time = [event timestamp];
    
    [self onMouseMove:&e];
}

- (void)mouseDragged:(NSEvent*)event {
    float scale = m_window.backingScaleFactor;
    float x = [event locationInWindow].x * scale;
    float y = [event locationInWindow].y * scale;
    
    MouseEvent e;
    e.position = Vector2(x, y);
    e.time = [event timestamp];
    
    [self onMouseDrag:&e];
}

@end
