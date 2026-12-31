#if !__has_feature(objc_arc)
#error "pkg/fletch_ios requires -fobjc-arc"
#endif

#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#import <GameController/GameController.h>
#import <CoreHaptics/CoreHaptics.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <dispatch/dispatch.h>
#include <mach/mach_time.h>
#include <math.h>
#include <os/lock.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "fletch_ios.h"
#include "fletch_spsc_audio.h"

#define FLETCH_IOS_EV_CAP 512u
#define FLETCH_TEX_INIT_CAP 32u
#define FLETCH_RING_SLOTS 3

#define FLETCH_MTL_CTX FletchIosCtx
#define FLETCH_MTL_FN(name) fletch_ios_##name
#define FLETCH_MTL_IS_IOS 1

#define FLETCH_MTL_DECL_TYPES
#include "fletch_metal_core.inc"
#undef FLETCH_MTL_DECL_TYPES

#if !TARGET_OS_IPHONE
static int32_t map_mac_keycode(unsigned short keycode) {
    switch (keycode) {
        case 0: return 0;     // A
        case 11: return 1;    // B
        case 8: return 2;     // C
        case 2: return 3;     // D
        case 14: return 4;    // E
        case 3: return 5;     // F
        case 5: return 6;     // G
        case 4: return 7;     // H
        case 34: return 8;    // I
        case 38: return 9;    // J
        case 40: return 10;   // K
        case 37: return 11;   // L
        case 46: return 12;   // M
        case 45: return 13;   // N
        case 31: return 14;   // O
        case 35: return 15;   // P
        case 12: return 16;   // Q
        case 15: return 17;   // R
        case 1: return 18;    // S
        case 17: return 19;   // T
        case 32: return 20;   // U
        case 9: return 21;    // V
        case 13: return 22;   // W
        case 7: return 23;    // X
        case 16: return 24;   // Y
        case 6: return 25;    // Z
        case 29: return 26;   // 0
        case 18: return 27;   // 1
        case 19: return 28;   // 2
        case 20: return 29;   // 3
        case 21: return 30;   // 4
        case 23: return 31;   // 5
        case 22: return 32;   // 6
        case 26: return 33;   // 7
        case 28: return 34;   // 8
        case 25: return 35;   // 9
        case 126: return 36;  // Up
        case 125: return 37;  // Down
        case 123: return 38;  // Left
        case 124: return 39;  // Right
        case 49: return 40;   // Space
        case 36: return 41;   // Enter
        case 53: return 42;   // Escape
        case 48: return 43;   // Tab
        case 51: return 44;   // Backspace
        case 117: return 45;  // Delete
        case 56: return 46;   // LeftShift
        case 60: return 47;   // RightShift
        case 59: return 48;   // LeftControl
        case 62: return 49;   // RightControl
        case 58: return 50;   // LeftAlt
        case 61: return 51;   // RightAlt
        case 55: return 52;   // LeftSuper
        case 54: return 53;   // RightSuper
        case 122: return 54;  // F1
        case 120: return 55;  // F2
        case 99: return 56;   // F3
        case 118: return 57;  // F4
        case 96: return 58;   // F5
        case 97: return 59;   // F6
        case 98: return 60;   // F7
        case 100: return 61;  // F8
        case 101: return 62;  // F9
        case 109: return 63;  // F10
        case 103: return 64;  // F11
        case 111: return 65;  // F12
        case 115: return 66;  // Home
        case 119: return 67;  // End
        case 116: return 68;  // PageUp
        case 121: return 69;  // PageDown
        case 114: return 70;  // Insert (Help)
        case 27:  return 71;  // Minus
        case 24:  return 72;  // Equal
        case 33:  return 73;  // LeftBracket
        case 30:  return 74;  // RightBracket
        case 42:  return 75;  // Backslash
        case 41:  return 76;  // Semicolon
        case 39:  return 77;  // Apostrophe
        case 43:  return 78;  // Comma
        case 47:  return 79;  // Period
        case 44:  return 80;  // Slash
        case 50:  return 81;  // Grave
        default: return -1;
    }
}

#endif


#if TARGET_OS_IPHONE
@interface FletchIosCtx : NSObject {
#else
@interface FletchIosCtx : NSObject <NSWindowDelegate> {
#endif
@public
    FLETCH_MTL_COMMON_IVARS
#if TARGET_OS_IPHONE
    UIView *metalView;
#else
    NSWindow *window;
    NSView *metalView;
#endif
    CAMetalLayer *metalLayer;

    BOOL offscreen;
    BOOL frameOpen;
    BOOL pendingClear;
    BOOL pendingDepthClear;
    BOOL hasSubmitted;
    BOOL semAcquired;
    BOOL cursorHidden;
    BOOL cursorUserHidden;
    BOOL cursorLocked;
    uint32_t width;
    uint32_t height;
    float scale;
    uint32_t blendMode;
    uint32_t depthTest3d;
    uint32_t depthWrite3d;
    uint32_t cullMode3d;
    uint32_t blendMode3d;
    BOOL scissorEnabled;
    int32_t scissorX;
    int32_t scissorY;
    int32_t scissorW;
    int32_t scissorH;
    MTLClearColor clearColor;
#if !TARGET_OS_IPHONE
    NSEventModifierFlags prevMods;
    uint8_t heldKeys[82];
    uint8_t cmdHeldKeys[82];
#endif

    FletchIosEvent events[FLETCH_IOS_EV_CAP];
    uint32_t evHead;
    uint32_t evTail;
    uint32_t evCount;
}
- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b;
@end

#if TARGET_OS_IPHONE
@interface FletchMetalView : UIView {
@public
    __weak FletchIosCtx *ctx;
}
@property (nonatomic, strong) NSMutableArray *touchSlots;
@end
#else
@interface FletchMetalView : NSView {
@public
    __weak FletchIosCtx *ctx;
}
@end
#endif

static size_t fletch_ios_utf8_trunc_len(const char *s, size_t totalLen, size_t maxBytes) {
    size_t n = totalLen < maxBytes ? totalLen : maxBytes;
    if (n < totalLen && n > 0u) {
        size_t back = n;
        while (back > 0u && (((uint8_t)s[back]) & 0xC0u) == 0x80u) {
            back -= 1u;
        }
        if (back < n) {
            uint8_t lead = (uint8_t)s[back];
            size_t need = 1u;
            if ((lead & 0xE0u) == 0xC0u) need = 2u;
            else if ((lead & 0xF0u) == 0xE0u) need = 3u;
            else if ((lead & 0xF8u) == 0xF0u) need = 4u;
            if (back + need > n) {
                n = back;
            }
        }
    }
    return n;
}

static void fletch_ios_stop_haptic_player(id __strong *slot);

@implementation FletchIosCtx

- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b {
    if (kind == FLETCH_IOS_EV_MOUSE_MOVE && evCount > 0u) {
        uint32_t last = (evTail + FLETCH_IOS_EV_CAP - 1u) % FLETCH_IOS_EV_CAP;
        if (events[last].kind == FLETCH_IOS_EV_MOUSE_MOVE && events[last].code == code) {
            if (code == 1u) {
                events[last].a += a;
                events[last].b += b;
            } else {
                events[last].a = a;
                events[last].b = b;
            }
            return;
        }
    }
    if (evCount >= FLETCH_IOS_EV_CAP) {
        if (kind == FLETCH_IOS_EV_MOUSE_MOVE) {
            return;
        }
        uint32_t dropIdx = FLETCH_IOS_EV_CAP;
        for (uint32_t k = 0u; k < evCount; k++) {
            uint32_t idx = (evHead + k) % FLETCH_IOS_EV_CAP;
            if (events[idx].kind == FLETCH_IOS_EV_MOUSE_MOVE) {
                dropIdx = k;
                break;
            }
        }
        if (dropIdx == FLETCH_IOS_EV_CAP) {
            return;
        }
        for (uint32_t k = dropIdx; k + 1u < evCount; k++) {
            uint32_t dst = (evHead + k) % FLETCH_IOS_EV_CAP;
            uint32_t src = (evHead + k + 1u) % FLETCH_IOS_EV_CAP;
            events[dst] = events[src];
        }
        evTail = (evTail + FLETCH_IOS_EV_CAP - 1u) % FLETCH_IOS_EV_CAP;
        evCount -= 1u;
    }
    FletchIosEvent ev;
    ev.kind = kind;
    ev.code = code;
    ev.a = a;
    ev.b = b;
    events[evTail] = ev;
    evTail = (evTail + 1u) % FLETCH_IOS_EV_CAP;
    evCount += 1u;
}

#if !TARGET_OS_IPHONE
- (BOOL)windowShouldClose:(NSWindow *)sender {
    (void)sender;
    [self pushEventKind:FLETCH_IOS_EV_CLOSE code:0u a:0.0f b:0.0f];
    return NO;
}

- (void)windowDidResize:(NSNotification *)notification {
    (void)notification;
    if (metalView == nil || metalLayer == nil || window == nil) {
        return;
    }
    CGFloat s = window.backingScaleFactor;
    if (s <= 0.0) {
        s = 1.0;
    }
    NSRect bounds = metalView.bounds;
    uint32_t newW = (uint32_t)(bounds.size.width > 1.0 ? bounds.size.width : 1.0);
    uint32_t newH = (uint32_t)(bounds.size.height > 1.0 ? bounds.size.height : 1.0);
    width = newW;
    height = newH;
    scale = (float)s;
    metalLayer.contentsScale = s;
    uint32_t dw = (uint32_t)((double)newW * (double)s + 0.5);
    uint32_t dh = (uint32_t)((double)newH * (double)s + 0.5);
    if (dw < 1u) dw = 1u;
    if (dh < 1u) dh = 1u;
    metalLayer.drawableSize = CGSizeMake((CGFloat)dw, (CGFloat)dh);
    [self pushEventKind:FLETCH_IOS_EV_RESIZE code:0u a:(float)newW b:(float)newH];
}

- (void)windowDidChangeBackingProperties:(NSNotification *)notification {
    [self windowDidResize:notification];
}

- (void)windowDidBecomeKey:(NSNotification *)notification {
    (void)notification;
    if (cursorUserHidden && !cursorHidden) {
        [NSCursor hide];
        cursorHidden = YES;
    }
}

- (void)windowDidResignKey:(NSNotification *)notification {
    (void)notification;
    if (cursorLocked) {
        CGAssociateMouseAndMouseCursorPosition(true);
        cursorLocked = NO;
    }
    if (cursorHidden) {
        [NSCursor unhide];
        cursorHidden = NO;
    }
    // Match fletch_mac.m: emit KEY_UP for held keys and modifier flags on focus loss.
    for (uint32_t i = 0u; i < 82u; i++) {
        if (heldKeys[i] != 0u || cmdHeldKeys[i] != 0u) {
            [self pushEventKind:FLETCH_IOS_EV_KEY_UP code:i a:0.0f b:0.0f];
            heldKeys[i] = 0u;
            cmdHeldKeys[i] = 0u;
        }
    }
    static const struct { NSEventModifierFlags mask; uint32_t key; } kModMap[8] = {
        { NX_DEVICELSHIFTKEYMASK, 46u },
        { NX_DEVICERSHIFTKEYMASK, 47u },
        { NX_DEVICELCTLKEYMASK,   48u },
        { NX_DEVICERCTLKEYMASK,   49u },
        { NX_DEVICELALTKEYMASK,   50u },
        { NX_DEVICERALTKEYMASK,   51u },
        { NX_DEVICELCMDKEYMASK,   52u },
        { NX_DEVICERCMDKEYMASK,   53u },
    };
    BOOL emittedDev = NO;
    for (int i = 0; i < 8; i++) {
        if ((prevMods & kModMap[i].mask) != 0) {
            [self pushEventKind:FLETCH_IOS_EV_KEY_UP code:kModMap[i].key a:0.0f b:0.0f];
            emittedDev = YES;
        }
    }
    if (!emittedDev) {
        if ((prevMods & NSEventModifierFlagShift) != 0) [self pushEventKind:FLETCH_IOS_EV_KEY_UP code:46u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagControl) != 0) [self pushEventKind:FLETCH_IOS_EV_KEY_UP code:48u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagOption) != 0) [self pushEventKind:FLETCH_IOS_EV_KEY_UP code:50u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagCommand) != 0) [self pushEventKind:FLETCH_IOS_EV_KEY_UP code:52u a:0.0f b:0.0f];
    }
    prevMods = 0;
    for (int hi = 0; hi < 4; hi++) {
        fletch_ios_stop_haptic_player(&hapticPlayersL[hi]);
        fletch_ios_stop_haptic_player(&hapticPlayersR[hi]);
    }
}
#endif

- (void)dealloc {
    if (texSlots != NULL) {
        for (size_t i = 0; i < texLen; i++) {
            texSlots[i].tex = nil;
        }
        free(texSlots);
        texSlots = NULL;
    }
    free(texFree);
    texFree = NULL;
    if (meshSlots != NULL) {
        for (size_t i = 0; i < meshLen; i++) {
            meshSlots[i].vbuf = nil;
            meshSlots[i].ibuf = nil;
            meshSlots[i].tbuf = nil;
            meshSlots[i].sbuf = nil;
            for (int r = 0; r < FLETCH_RING_SLOTS; r++) {
                meshSlots[i].vbufRing[r] = nil;
                meshSlots[i].ibufRing[r] = nil;
            }
        }
        free(meshSlots);
        meshSlots = NULL;
    }
    free(meshFree);
    meshFree = NULL;
    free(pendingTangs);
    pendingTangs = NULL;
    fallbackTangBuf = nil;
    for (int i = 0; i < FLETCH_RING_SLOTS; i++) {
        tbuf3d[i] = nil;
        skinBoneBuf[i] = nil;
        skinBoneCap[i] = 0u;
        skinBoneOff[i] = 0u;
        texStageBuf[i] = nil;
        texStagePtr[i] = NULL;
        texStageCap[i] = 0u;
        texStageOff[i] = 0u;
        quadBuf[i] = nil;
        quadBufCap[i] = 0u;
        quadBufOff[i] = 0u;
    }
    epochObj = nil;
    if (rtSlots != NULL) {
        for (size_t i = 0; i < rtLen; i++) {
            rtSlots[i].depthTex = nil;
            rtSlots[i].msaaColorTex = nil;
            rtSlots[i].msaaDepthTex = nil;
        }
        free(rtSlots);
        rtSlots = NULL;
    }
    free(rtFree);
    rtFree = NULL;
    if (shaderSlots != NULL) {
        for (size_t i = 0; i < shaderLen; i++) {
            shaderSlots[i].vs = nil;
            shaderSlots[i].fs = nil;
            for (int f = 0; f < 3; f++) {
                for (int b = 0; b < 8; b++) {
                    shaderSlots[i].pso[f][b] = nil;
                    shaderSlots[i].psoQuad[f][b] = nil;
                }
            }
            for (int b = 0; b < 8; b++) {
                shaderSlots[i].psoMsaa[b] = nil;
                shaderSlots[i].psoMsaaHdr[b] = nil;
                shaderSlots[i].psoQuadMsaa[b] = nil;
                shaderSlots[i].psoQuadMsaaHdr[b] = nil;
            }
            shaderSlots[i].vsQuad = nil;
        }
        free(shaderSlots);
        shaderSlots = NULL;
    }
    free(shaderFree);
    shaderFree = NULL;
    if (shader3dSlots != NULL) {
        for (size_t i = 0; i < shader3dLen; i++) {
            shader3dSlots[i].vs = nil;
            shader3dSlots[i].vsInst = nil;
            shader3dSlots[i].vsSkinInst = nil;
            shader3dSlots[i].vsShadow = nil;
            shader3dSlots[i].vsShadowInst = nil;
            shader3dSlots[i].vsShadowSkinInst = nil;
            shader3dSlots[i].fs = nil;
            for (int f = 0; f < 3; f++) {
                for (int b = 0; b < 7; b++) {
                    shader3dSlots[i].pso[f][b] = nil;
                    shader3dSlots[i].psoInst[f][b] = nil;
                    shader3dSlots[i].psoSkinInst[f][b] = nil;
                }
            }
            for (int b = 0; b < 7; b++) {
                shader3dSlots[i].psoMsaa[b] = nil;
                shader3dSlots[i].psoInstMsaa[b] = nil;
                shader3dSlots[i].psoSkinInstMsaa[b] = nil;
                shader3dSlots[i].psoMsaaHdr[b] = nil;
                shader3dSlots[i].psoInstMsaaHdr[b] = nil;
                shader3dSlots[i].psoSkinInstMsaaHdr[b] = nil;
            }
            shader3dSlots[i].psoShadow = nil;
            shader3dSlots[i].psoShadowInst = nil;
            shader3dSlots[i].psoShadowSkinInst = nil;
        }
        free(shader3dSlots);
        shader3dSlots = NULL;
    }
    free(shader3dFree);
    shader3dFree = NULL;
    free(stagedCmds);
    stagedCmds = NULL;
    for (int i = 0; i < FLETCH_RING_SLOTS; i++) {
        instBuf[i] = nil;
    }
}
@end

#if TARGET_OS_IPHONE
@implementation FletchMetalView
+ (Class)layerClass { return [CAMetalLayer class]; }
- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (self != nil) {
        self.multipleTouchEnabled = YES;
        _touchSlots = [NSMutableArray arrayWithCapacity:10u];
        for (NSUInteger i = 0u; i < 10u; i++) { [_touchSlots addObject:[NSNull null]]; }
    }
    return self;
}
- (void)didMoveToWindow {
    [super didMoveToWindow];
    if (self.window != nil) {
        [self setNeedsLayout];
        [self layoutIfNeeded];
    }
}
- (void)willMoveToWindow:(UIWindow *)newWindow {
    [super willMoveToWindow:newWindow];
    if (newWindow == nil) {
        BOOL hadActive = NO;
        for (NSUInteger i = 0u; i < _touchSlots.count; i++) {
            if (_touchSlots[i] != [NSNull null]) {
                hadActive = YES;
                _touchSlots[i] = [NSNull null];
            }
        }
        if (hadActive && ctx != nil) {
            [ctx pushEventKind:FLETCH_IOS_EV_TOUCH_CANCEL code:0u a:0.0f b:0.0f];
        }
    }
}
- (void)clearTouchSlots {
    for (NSUInteger i = 0u; i < _touchSlots.count; i++) _touchSlots[i] = [NSNull null];
}
- (void)layoutSubviews {
    [super layoutSubviews];
    FletchIosCtx *c = ctx;
    if (c == nil || c->metalLayer == nil) return;
    CGFloat s = (self.window != nil && self.window.screen != nil && self.window.screen.scale > 0.0)
        ? self.window.screen.scale : 1.0;
    uint32_t nw = (uint32_t)(self.bounds.size.width > 1.0 ? self.bounds.size.width : 1.0);
    uint32_t nh = (uint32_t)(self.bounds.size.height > 1.0 ? self.bounds.size.height : 1.0);
    if (nw != c->width || nh != c->height || (float)s != c->scale) {
        c->width = nw; c->height = nh; c->scale = (float)s;
        c->metalLayer.contentsScale = s;
        c->metalLayer.drawableSize = CGSizeMake(floor((CGFloat)nw * s + 0.5), floor((CGFloat)nh * s + 0.5));
        [c pushEventKind:FLETCH_IOS_EV_RESIZE code:0u a:(float)nw b:(float)nh];
    }
}
- (uint32_t)slotForTouch:(UITouch *)t assign:(BOOL)assign remove:(BOOL)remove {
    NSUInteger idx = [_touchSlots indexOfObjectIdenticalTo:t];
    if (idx == NSNotFound && assign) {
        for (NSUInteger i = 0u; i < _touchSlots.count; i++) {
            if (_touchSlots[i] == [NSNull null]) { _touchSlots[i] = t; idx = i; break; }
        }
    }
    if (idx == NSNotFound) return 0u;
    if (remove) _touchSlots[idx] = [NSNull null];
    return (uint32_t)(idx + 1u);
}
- (void)pushTouches:(NSSet<UITouch *> *)touches kind:(uint32_t)kind {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    BOOL assign = (kind == FLETCH_IOS_EV_TOUCH_DOWN || kind == FLETCH_IOS_EV_TOUCH_MOVE);
    BOOL rem = (kind == FLETCH_IOS_EV_TOUCH_UP);
    for (UITouch *t in touches) {
        CGPoint p = [t locationInView:self];
        uint32_t tid = [self slotForTouch:t assign:assign remove:rem];
        if (tid != 0u) [c pushEventKind:kind code:tid a:(float)p.x b:(float)p.y];
    }
}
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { (void)event; [self pushTouches:touches kind:FLETCH_IOS_EV_TOUCH_DOWN]; }
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { (void)event; [self pushTouches:touches kind:FLETCH_IOS_EV_TOUCH_MOVE]; }
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { (void)event; [self pushTouches:touches kind:FLETCH_IOS_EV_TOUCH_UP]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event; (void)touches;
    for (NSUInteger i = 0u; i < _touchSlots.count; i++) _touchSlots[i] = [NSNull null];
    FletchIosCtx *c = ctx;
    if (c != nil) [c pushEventKind:FLETCH_IOS_EV_TOUCH_CANCEL code:0u a:0.0f b:0.0f];
}
@end
#else
@implementation FletchMetalView

- (BOOL)wantsUpdateLayer {
    return YES;
}

- (CALayer *)makeBackingLayer {
    CAMetalLayer *layer = [CAMetalLayer layer];
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    // Kept readable upfront for synchronous readback and screen-grab parity;
    // mtl_ensure_layer_readable guards external host-created layers.
    layer.framebufferOnly = NO;
    return layer;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (NSPoint)toTopLeft:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    NSRect bounds = self.bounds;
    return NSMakePoint(loc.x, bounds.size.height - loc.y);
}

- (void)keyDown:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) {
        return;
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0) {
        if (key < 82) {
            c->heldKeys[key] = 1u;
            if ((event.modifierFlags & NSEventModifierFlagCommand) != 0) {
                c->cmdHeldKeys[key] = 1u;
            }
        }
        if (event.isARepeat) {
            [c pushEventKind:FLETCH_IOS_EV_KEY_REPEAT code:(uint32_t)key a:0.0f b:0.0f];
        } else {
            [c pushEventKind:FLETCH_IOS_EV_KEY_DOWN code:(uint32_t)key a:0.0f b:0.0f];
        }
    }
    NSEventModifierFlags mods = event.modifierFlags;
    BOOL hasChord = (mods & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) != 0u;
    NSString *chars = hasChord ? nil : event.characters;
    if (chars != nil && chars.length > 0u) {
        for (NSUInteger i = 0u; i < chars.length; i++) {
            unichar ch = [chars characterAtIndex:i];
            uint32_t cp = (uint32_t)ch;
            if (ch >= 0xD800u && ch <= 0xDBFFu) {
                if (i + 1u < chars.length) {
                    unichar lo = [chars characterAtIndex:i + 1u];
                    if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                        cp = 0x10000u + (((uint32_t)(ch - 0xD800u)) << 10u) + (uint32_t)(lo - 0xDC00u);
                        i += 1u;
                    } else {
                        continue;
                    }
                } else {
                    continue;
                }
            } else if (ch >= 0xDC00u && ch <= 0xDFFFu) {
                continue;
            }
            if (cp >= 32u && cp != 127u && (cp < 0xF700u || cp > 0xF8FFu)) {
                [c pushEventKind:FLETCH_IOS_EV_CHAR code:cp a:0.0f b:0.0f];
            }
        }
    }
}

- (void)keyUp:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) {
        return;
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0) {
        if (key < 82) {
            c->heldKeys[key] = 0u;
            c->cmdHeldKeys[key] = 0u;
        }
        [c pushEventKind:FLETCH_IOS_EV_KEY_UP code:(uint32_t)key a:0.0f b:0.0f];
    }
}

- (void)flagsChanged:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) {
        return;
    }
    NSEventModifierFlags prev = c->prevMods;
    NSEventModifierFlags mods = event.modifierFlags;
    NSEventModifierFlags diff = mods ^ prev;
    c->prevMods = mods;
    static const struct { NSEventModifierFlags mask; uint32_t key; } kModMap[8] = {
        { NX_DEVICELSHIFTKEYMASK, 46u },
        { NX_DEVICERSHIFTKEYMASK, 47u },
        { NX_DEVICELCTLKEYMASK,   48u },
        { NX_DEVICERCTLKEYMASK,   49u },
        { NX_DEVICELALTKEYMASK,   50u },
        { NX_DEVICERALTKEYMASK,   51u },
        { NX_DEVICELCMDKEYMASK,   52u },
        { NX_DEVICERCMDKEYMASK,   53u },
    };
    BOOL emittedDev = NO;
    for (int i = 0; i < 8; i++) {
        if ((diff & kModMap[i].mask) != 0) {
            BOOL down = (mods & kModMap[i].mask) != 0;
            [c pushEventKind:(down ? FLETCH_IOS_EV_KEY_DOWN : FLETCH_IOS_EV_KEY_UP) code:kModMap[i].key a:0.0f b:0.0f];
            emittedDev = YES;
        }
    }
    if (!emittedDev && diff != 0) {
        int32_t key = map_mac_keycode(event.keyCode);
        if (key >= 0) {
            BOOL down = NO;
            BOOL matched = YES;
            if (diff & NSEventModifierFlagShift) {
                down = (mods & NSEventModifierFlagShift) != 0;
            } else if (diff & NSEventModifierFlagControl) {
                down = (mods & NSEventModifierFlagControl) != 0;
            } else if (diff & NSEventModifierFlagOption) {
                down = (mods & NSEventModifierFlagOption) != 0;
            } else if (diff & NSEventModifierFlagCommand) {
                down = (mods & NSEventModifierFlagCommand) != 0;
            } else {
                matched = NO;
            }
            if (matched) {
                [c pushEventKind:(down ? FLETCH_IOS_EV_KEY_DOWN : FLETCH_IOS_EV_KEY_UP) code:(uint32_t)key a:0.0f b:0.0f];
            }
        }
    }
    if ((prev & NSEventModifierFlagCommand) != 0 && (mods & NSEventModifierFlagCommand) == 0) {
        for (uint32_t i = 0u; i < 82u; i++) {
            if (c->cmdHeldKeys[i] != 0u) {
                [c pushEventKind:FLETCH_IOS_EV_KEY_UP code:i a:0.0f b:0.0f];
                c->cmdHeldKeys[i] = 0u;
                c->heldKeys[i] = 0u;
            }
        }
    }
}

- (void)mouseDown:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_IOS_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_IOS_EV_MOUSE_DOWN code:0u a:(float)p.x b:(float)p.y];
}

- (void)mouseUp:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_IOS_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_IOS_EV_MOUSE_UP code:0u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseDown:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_IOS_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_IOS_EV_MOUSE_DOWN code:1u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseUp:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_IOS_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_IOS_EV_MOUSE_UP code:1u a:(float)p.x b:(float)p.y];
}

- (void)otherMouseDown:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:FLETCH_IOS_EV_MOUSE_DOWN code:btn a:(float)p.x b:(float)p.y];
}

- (void)otherMouseUp:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:FLETCH_IOS_EV_MOUSE_UP code:btn a:(float)p.x b:(float)p.y];
}

- (void)mouseMoved:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    if (c->cursorLocked) {
        [c pushEventKind:FLETCH_IOS_EV_MOUSE_MOVE code:1u a:(float)event.deltaX b:(float)event.deltaY];
    } else {
        NSPoint p = [self toTopLeft:event];
        [c pushEventKind:FLETCH_IOS_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    }
}

- (void)mouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)rightMouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)scrollWheel:(NSEvent *)event {
    FletchIosCtx *c = ctx;
    if (c == nil) return;
    [c pushEventKind:FLETCH_IOS_EV_MOUSE_WHEEL
                code:0u
                   a:(float)event.scrollingDeltaX
                   b:(float)event.scrollingDeltaY];
}

@end

#endif

static void configure_blend(MTLRenderPipelineColorAttachmentDescriptor *att, uint32_t blendMode) {
    if (blendMode == 4u) { // Opaque (blending disabled)
        att.blendingEnabled = NO;
        att.writeMask = MTLColorWriteMaskAll;
        return;
    }
    if (blendMode == 7u) { // NoColorWrite (stencil mask write)
        att.blendingEnabled = NO;
        att.writeMask = MTLColorWriteMaskNone;
        return;
    }
    att.blendingEnabled = YES;
    att.writeMask = MTLColorWriteMaskAll;
    att.rgbBlendOperation = MTLBlendOperationAdd;
    att.alphaBlendOperation = MTLBlendOperationAdd;
    switch (blendMode) {
        case 1u: // Additive
            att.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
            att.destinationRGBBlendFactor = MTLBlendFactorOne;
            att.sourceAlphaBlendFactor = MTLBlendFactorZero;
            att.destinationAlphaBlendFactor = MTLBlendFactorOne;
            break;
        case 2u: // Multiply
            att.sourceRGBBlendFactor = MTLBlendFactorDestinationColor;
            att.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            att.sourceAlphaBlendFactor = MTLBlendFactorZero;
            att.destinationAlphaBlendFactor = MTLBlendFactorOne;
            break;
        case 3u: // Premultiplied
            att.sourceRGBBlendFactor = MTLBlendFactorOne;
            att.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            att.sourceAlphaBlendFactor = MTLBlendFactorOne;
            att.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            break;
        case 5u: // Screen
            att.sourceRGBBlendFactor = MTLBlendFactorOneMinusDestinationColor;
            att.destinationRGBBlendFactor = MTLBlendFactorOne;
            att.sourceAlphaBlendFactor = MTLBlendFactorZero;
            att.destinationAlphaBlendFactor = MTLBlendFactorOne;
            break;
        case 6u: // Subtract
            att.rgbBlendOperation = MTLBlendOperationReverseSubtract;
            att.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
            att.destinationRGBBlendFactor = MTLBlendFactorOne;
            att.sourceAlphaBlendFactor = MTLBlendFactorZero;
            att.destinationAlphaBlendFactor = MTLBlendFactorOne;
            break;
        default: // Straight-alpha src-over matching fletch.Framebuffer.set_pixel.
            att.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
            att.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            att.sourceAlphaBlendFactor = MTLBlendFactorOne;
            att.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            break;
    }
}

#define FLETCH_MTL_IMPL_INIT
#include "fletch_metal_core.inc"
#undef FLETCH_MTL_IMPL_INIT
uint64_t fletch_ios_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    @autoreleasepool {
        FletchIosCtx *ctx = [[FletchIosCtx alloc] init];
        if (!init_metal_common(ctx, MTLPixelFormatRGBA8Unorm)) {
            return 0u;
        }
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        td.storageMode = MTLStorageModePrivate;
        td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        id<MTLTexture> target = [ctx->device newTextureWithDescriptor:td];
        if (target == nil) {
            return 0u;
        }
        ctx->offscreen = YES;
        ctx->offscreenTex = target;
        ctx->width = w;
        ctx->height = h;
        ctx->scale = 1.0f;
        return (uint64_t)(uintptr_t)CFBridgingRetain(ctx);
    }
}

uint64_t fletch_ios_app_create(uint32_t w, uint32_t h) {
    return fletch_ios_window_create("fletch_ios", w, h);
}

#if TARGET_OS_IPHONE
uint64_t fletch_ios_window_create(const char *title, uint32_t w, uint32_t h) {
    (void)title;
    if (w == 0u || h == 0u) return 0u;
    @autoreleasepool {
        FletchIosCtx *ctx = [[FletchIosCtx alloc] init];
        if (!init_metal_common(ctx, MTLPixelFormatBGRA8Unorm)) return 0u;
        CGFloat scale = 1.0;
        for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
            if ([scene isKindOfClass:[UIWindowScene class]]) {
                UIWindowScene *ws = (UIWindowScene *)scene;
                CGFloat sc = ws.screen.scale;
                if (sc >= 1.0) { scale = sc; break; }
            }
        }
        CGRect rect = CGRectMake(0.0, 0.0, (CGFloat)w, (CGFloat)h);
        FletchMetalView *view = [[FletchMetalView alloc] initWithFrame:rect];
        view->ctx = ctx;
        CAMetalLayer *layer = (CAMetalLayer *)view.layer;
        layer.device = ctx->device;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        // Kept readable upfront for synchronous readback and screen-grab parity;
        // mtl_ensure_layer_readable guards external host-created layers.
        layer.framebufferOnly = NO;
        layer.contentsScale = scale;
        layer.drawableSize = CGSizeMake(floor((CGFloat)w * scale + 0.5), floor((CGFloat)h * scale + 0.5));
        ctx->offscreen = NO;
        ctx->metalView = view;
        ctx->metalLayer = layer;
        ctx->width = w;
        ctx->height = h;
        ctx->scale = (float)scale;
        return (uint64_t)(uintptr_t)CFBridgingRetain(ctx);
    }
}
void *fletch_ios_window_view(uint64_t handle) {
    if (handle == 0u) return NULL;
    FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
    return (__bridge void *)ctx->metalView;
}
void *fletch_ios_window_layer(uint64_t handle) {
    if (handle == 0u) return NULL;
    FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
    return (__bridge void *)ctx->metalLayer;
}
#else
void *fletch_ios_window_view(uint64_t handle) { (void)handle; return NULL; }
void *fletch_ios_window_layer(uint64_t handle) { (void)handle; return NULL; }
uint64_t fletch_ios_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        static BOOL s_app_launched = NO;
        if (!s_app_launched) {
            [NSApp finishLaunching];
            s_app_launched = YES;
        }

        FletchIosCtx *ctx = [[FletchIosCtx alloc] init];
        if (!init_metal_common(ctx, MTLPixelFormatBGRA8Unorm)) {
            return 0u;
        }

        NSRect rect = NSMakeRect(0, 0, (CGFloat)w, (CGFloat)h);
        NSWindowStyleMask style =
            NSWindowStyleMaskTitled |
            NSWindowStyleMaskClosable |
            NSWindowStyleMaskMiniaturizable |
            NSWindowStyleMaskResizable;
        NSWindow *win = [[NSWindow alloc] initWithContentRect:rect
                                                    styleMask:style
                                                      backing:NSBackingStoreBuffered
                                                        defer:NO];
        win.releasedWhenClosed = NO;
        NSString *nsTitle = (title != NULL) ? [NSString stringWithUTF8String:title] : @"fletch";
        win.title = nsTitle != nil ? nsTitle : @"fletch";
        win.acceptsMouseMovedEvents = YES;
        win.delegate = ctx;

        FletchMetalView *view = [[FletchMetalView alloc] initWithFrame:rect];
        view.wantsLayer = YES;
        view->ctx = ctx;
        CAMetalLayer *layer = (CAMetalLayer *)view.layer;
        layer.device = ctx->device;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        layer.displaySyncEnabled = YES;
        CGFloat s = win.backingScaleFactor;
        if (s <= 0.0) {
            s = 1.0;
        }
        layer.contentsScale = s;
        uint32_t dw = (uint32_t)((double)w * (double)s + 0.5);
        uint32_t dh = (uint32_t)((double)h * (double)s + 0.5);
        if (dw < 1u) dw = 1u;
        if (dh < 1u) dh = 1u;
        layer.drawableSize = CGSizeMake((CGFloat)dw, (CGFloat)dh);
        win.contentView = view;
        [win center];
        [win makeKeyAndOrderFront:nil];
        [win makeFirstResponder:view];
        [NSApp activateIgnoringOtherApps:YES];

        ctx->offscreen = NO;
        ctx->window = win;
        ctx->metalView = view;
        ctx->metalLayer = layer;
        ctx->width = w;
        ctx->height = h;
        ctx->scale = (float)s;
        return (uint64_t)(uintptr_t)CFBridgingRetain(ctx);
    }
}

#endif

void fletch_ios_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    @autoreleasepool {
        FletchIosCtx *ctx = (__bridge_transfer FletchIosCtx *)(void *)(uintptr_t)handle;
        end_active_encoder(ctx);
        if (ctx->currentCmdBuf == nil && !ctx->offscreen && ctx->currentDrawable != nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        if (ctx->currentCmdBuf != nil) {
            [ctx->currentCmdBuf commit];
            [ctx->currentCmdBuf waitUntilCompleted];
            ctx->currentCmdBuf = nil;
        }
        if (ctx->lastSubmittedCmdBuf != nil) {
            [ctx->lastSubmittedCmdBuf waitUntilCompleted];
            ctx->lastSubmittedCmdBuf = nil;
        }
        if (ctx->semAcquired && ctx->frameSem != nil) {
            dispatch_semaphore_signal(ctx->frameSem);
            ctx->semAcquired = NO;
        }
        if (ctx->frameSem != nil) {
            for (int i = 0; i < FLETCH_RING_SLOTS; i++) {
                dispatch_semaphore_wait(ctx->frameSem, DISPATCH_TIME_FOREVER);
            }
            for (int i = 0; i < FLETCH_RING_SLOTS; i++) {
                dispatch_semaphore_signal(ctx->frameSem);
            }
        }
        ctx->currentDrawable = nil;
        if (@available(iOS 14.0, macOS 11.0, *)) {
            for (int hi = 0; hi < 4; hi++) {
                id<CHHapticPatternPlayer> pl = (id<CHHapticPatternPlayer>)ctx->hapticPlayersL[hi];
                id<CHHapticPatternPlayer> pr = (id<CHHapticPatternPlayer>)ctx->hapticPlayersR[hi];
                if (pl != nil) {
                    NSError *stopErr = nil;
                    @try { [pl stopAtTime:CHHapticTimeImmediate error:&stopErr]; } @catch (NSException *ignored) { (void)ignored; }
                    (void)stopErr;
                    ctx->hapticPlayersL[hi] = nil;
                }
                if (pr != nil) {
                    NSError *stopErr = nil;
                    @try { [pr stopAtTime:CHHapticTimeImmediate error:&stopErr]; } @catch (NSException *ignored) { (void)ignored; }
                    (void)stopErr;
                    ctx->hapticPlayersR[hi] = nil;
                }
                CHHapticEngine *el = (CHHapticEngine *)ctx->hapticEnginesL[hi];
                CHHapticEngine *er = (CHHapticEngine *)ctx->hapticEnginesR[hi];
                if (el != nil) {
                    @try { [el stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
                    ctx->hapticEnginesL[hi] = nil;
                }
                if (er != nil) {
                    @try { [er stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
                    ctx->hapticEnginesR[hi] = nil;
                }
                ctx->hapticControllers[hi] = nil;
                ctx->hapticUsingDefault[hi] = NO;
            }
        }
#if !TARGET_OS_IPHONE
        if (ctx->window != nil) {
            ctx->window.delegate = nil;
            [ctx->window close];
            ctx->window = nil;
        }
#endif
        if (ctx->metalView != nil) {
#if TARGET_OS_IPHONE
            [(FletchMetalView *)ctx->metalView clearTouchSlots];
#endif
            ((FletchMetalView *)ctx->metalView)->ctx = nil;
            ctx->metalView = nil;
        }
        ctx->metalLayer = nil;
        ctx->offscreenTex = nil;
        ctx->depthTex = nil;
        ctx->whiteTex = nil;
        ctx->screenGrabTex = nil;
        for (int i = 0; i < FLETCH_RING_SLOTS; i++) {
            ctx->vbuf[i] = nil;
            ctx->vbufPtr[i] = NULL;
            ctx->ibuf[i] = nil;
            ctx->ibufPtr[i] = NULL;
            ctx->vbuf3d[i] = nil;
            ctx->ibuf3d[i] = nil;
            ctx->quadBuf[i] = nil;
            ctx->quadBufCap[i] = 0u;
            ctx->quadBufOff[i] = 0u;
        }
        ctx->depthState2d = nil;
        ctx->depthState3d = nil;
        for (int dt = 0; dt < 3; dt++) {
            for (int dw = 0; dw < 2; dw++) {
                ctx->depthStates3d[dt][dw] = nil;
            }
        }
        for (int sm = 0; sm < 5; sm++) {
            ctx->depthState2dStencil[sm] = nil;
        }
        ctx->depthStateSkybox = nil;
        for (int f = 0; f < 3; f++) {
            for (int b = 0; b < 8; b++) {
                ctx->pipeline2d[f][b] = nil;
            }
            for (int b = 0; b < 7; b++) {
                ctx->pipeline3d[f][b] = nil;
                ctx->pipeline3dInst[f][b] = nil;
                ctx->pipeline3dSkinInst[f][b] = nil;
            }
            ctx->pipelineSkybox[f] = nil;
        }
        for (int b = 0; b < 8; b++) {
            ctx->pipeline2dMsaa[b] = nil;
            ctx->pipeline2dMsaaHdr[b] = nil;
        }
        for (int b = 0; b < 7; b++) {
            ctx->pipeline3dMsaa[b] = nil;
            ctx->pipeline3dInstMsaa[b] = nil;
            ctx->pipeline3dSkinInstMsaa[b] = nil;
            ctx->pipeline3dMsaaHdr[b] = nil;
            ctx->pipeline3dInstMsaaHdr[b] = nil;
            ctx->pipeline3dSkinInstMsaaHdr[b] = nil;
        }
        ctx->pipelineSkyboxMsaa = nil;
        ctx->pipelineSkyboxMsaaHdr = nil;
        for (int i = 0; i < 30; i++) {
            ctx->samplers[i] = nil;
        }
#if !TARGET_OS_IPHONE
        if (ctx->cursorLocked) {
            CGAssociateMouseAndMouseCursorPosition(true);
            ctx->cursorLocked = NO;
        }
        ctx->cursorUserHidden = NO;
        if (ctx->cursorHidden) {
            [NSCursor unhide];
            ctx->cursorHidden = NO;
        }
#endif
        ctx->queue = nil;
        ctx->device = nil;
    }
}

uint32_t fletch_ios_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
    return (uint32_t)active_viewport_w(ctx);
}

uint32_t fletch_ios_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
    return (uint32_t)active_viewport_h(ctx);
}

float fletch_ios_scale(uint64_t handle) {
    if (handle == 0u) return 1.0f;
    FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
    return ctx->scale;
}

#if TARGET_OS_IPHONE
void fletch_ios_set_cursor_hidden(uint64_t handle, int32_t hidden) { (void)handle; (void)hidden; }
#else
static void fletch_ios_sync_cursor_visibility(FletchIosCtx *ctx) {
    if (ctx == nil || ctx->offscreen) return;
    BOOL want = ctx->cursorUserHidden || ctx->cursorLocked;
    if (want && !ctx->cursorHidden) {
        [NSCursor hide];
        ctx->cursorHidden = YES;
    } else if (!want && ctx->cursorHidden) {
        [NSCursor unhide];
        ctx->cursorHidden = NO;
    }
}

void fletch_ios_set_cursor_hidden(uint64_t handle, int32_t hidden) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
        if (ctx->offscreen) return;
        ctx->cursorUserHidden = hidden != 0;
        fletch_ios_sync_cursor_visibility(ctx);
    }
}
#endif

#if TARGET_OS_IPHONE
void fletch_ios_set_cursor_locked(uint64_t handle, int32_t locked) { (void)handle; (void)locked; }
#else
void fletch_ios_set_cursor_locked(uint64_t handle, int32_t locked) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
        if (ctx->offscreen) return;
        BOOL want = locked != 0;
        if (want != ctx->cursorLocked) {
            ctx->cursorLocked = want;
            CGAssociateMouseAndMouseCursorPosition(!want);
            fletch_ios_sync_cursor_visibility(ctx);
        }
    }
}
#endif

#if TARGET_OS_IPHONE
void fletch_ios_toggle_fullscreen(uint64_t handle) { (void)handle; }
#else
void fletch_ios_toggle_fullscreen(uint64_t handle) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            [ctx->window toggleFullScreen:nil];
        }
    }
}
#endif

#if TARGET_OS_IPHONE
void fletch_ios_set_title(uint64_t handle, const char *title) { (void)handle; (void)title; }
#else
void fletch_ios_set_title(uint64_t handle, const char *title) {
    if (handle == 0u || title == NULL) return;
    @autoreleasepool {
        FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            NSString *ns = [NSString stringWithUTF8String:title];
            if (ns != nil) {
                ctx->window.title = ns;
            }
        }
    }
}
#endif

#if TARGET_OS_IPHONE
void fletch_ios_set_size(uint64_t handle, uint32_t w, uint32_t h) { (void)handle; (void)w; (void)h; }
#else
void fletch_ios_set_size(uint64_t handle, uint32_t w, uint32_t h) {
    if (handle == 0u || w == 0u || h == 0u) return;
    @autoreleasepool {
        FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            [ctx->window setContentSize:NSMakeSize((CGFloat)w, (CGFloat)h)];
            ctx->width = w;
            ctx->height = h;
            if (ctx->metalLayer != nil) {
                CGFloat s = ctx->window.backingScaleFactor;
                if (s <= 0.0) s = 1.0;
                ctx->scale = (float)s;
                ctx->metalLayer.contentsScale = s;
                ctx->metalLayer.drawableSize = CGSizeMake(floor((CGFloat)w * s + 0.5), floor((CGFloat)h * s + 0.5));
            }
        }
    }
}
#endif

uint64_t fletch_ios_now_ns(void) {
    static mach_timebase_info_data_t info = {0, 0};
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        mach_timebase_info(&info);
    });
    if (info.denom == 0u) return 0u;
    uint64_t ticks = mach_absolute_time();
    return (uint64_t)(((__uint128_t)ticks * info.numer) / info.denom);
}

uint32_t fletch_ios_poll_events(uint64_t handle, FletchIosEvent *out_events, size_t cap) {
    if (handle == 0u) {
        return 0u;
    }
    @autoreleasepool {
        FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
#if !TARGET_OS_IPHONE
        if (!ctx->offscreen) {
            NSEvent *ev = nil;
            while ((ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate distantPast]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES]) != nil) {
                [NSApp sendEvent:ev];
            }
            [NSApp updateWindows];
        }
#endif
        if (out_events == NULL || cap == 0u) {
            return 0u;
        }
        uint32_t n = 0u;
        while (ctx->evCount > 0u && (size_t)n < cap) {
            out_events[n] = ctx->events[ctx->evHead];
            ctx->evHead = (ctx->evHead + 1u) % FLETCH_IOS_EV_CAP;
            ctx->evCount -= 1u;
            n += 1u;
        }
        return n;
    }
}

static uint64_t alloc_tex_slot(FletchIosCtx *ctx, id<MTLTexture> tex, uint32_t w, uint32_t h) {
    uint32_t slot = 0u;
    uint32_t gen = 1u;
    if (ctx->texFreeLen > 0u) {
        ctx->texFreeLen -= 1u;
        slot = ctx->texFree[ctx->texFreeLen];
        gen = ctx->texSlots[slot].gen;
        ctx->texSlots[slot].tex = tex;
        ctx->texSlots[slot].alive = 1u;
        ctx->texSlots[slot].width = w;
        ctx->texSlots[slot].height = h;
        ctx->texSlots[slot].filter = 0u;
        ctx->texSlots[slot].wrap = 0u;
        ctx->texSlots[slot].aniso = 0u;
        ctx->texSlots[slot].rt_owned = 0u;
        ctx->texSlots[slot].is_depth = 0u;
        ctx->texSlots[slot].is_compressed = 0u;
    } else {
        if (ctx->texLen >= ctx->texCap) {
            size_t newCap = ctx->texCap * 2u;
            FletchTexSlot *next = calloc(newCap, sizeof(FletchTexSlot));
            if (next == NULL) {
                return 0u;
            }
            for (size_t i = 0; i < ctx->texCap; i++) {
                next[i].tex = ctx->texSlots[i].tex;
                next[i].gen = ctx->texSlots[i].gen;
                next[i].alive = ctx->texSlots[i].alive;
                next[i].width = ctx->texSlots[i].width;
                next[i].height = ctx->texSlots[i].height;
                next[i].filter = ctx->texSlots[i].filter;
                next[i].wrap = ctx->texSlots[i].wrap;
                next[i].aniso = ctx->texSlots[i].aniso;
                next[i].rt_owned = ctx->texSlots[i].rt_owned;
                next[i].is_depth = ctx->texSlots[i].is_depth;
                next[i].is_compressed = ctx->texSlots[i].is_compressed;
                ctx->texSlots[i].tex = nil;
            }
            free(ctx->texSlots);
            ctx->texSlots = next;
            ctx->texCap = newCap;
        }
        slot = (uint32_t)ctx->texLen;
        ctx->texLen += 1u;
        ctx->texSlots[slot].tex = tex;
        ctx->texSlots[slot].gen = 1u;
        ctx->texSlots[slot].alive = 1u;
        ctx->texSlots[slot].width = w;
        ctx->texSlots[slot].height = h;
        ctx->texSlots[slot].filter = 0u;
        ctx->texSlots[slot].wrap = 0u;
        ctx->texSlots[slot].aniso = 0u;
        ctx->texSlots[slot].rt_owned = 0u;
        ctx->texSlots[slot].is_depth = 0u;
        ctx->texSlots[slot].is_compressed = 0u;
    }
    return ((uint64_t)gen << 32) | (uint64_t)slot;
}

#define FLETCH_MTL_IMPL_API
#include "fletch_metal_core.inc"
#undef FLETCH_MTL_IMPL_API

__attribute__((weak_import)) extern uint32_t fletch_ios_audio_pull_cb(uint64_t ctx, float *out_pcm, size_t sample_count);

typedef struct FletchAudioCtx {
    FletchSpscRing spsc;
    pthread_t pull_worker;
    _Atomic int32_t pull_started;
    _Atomic int32_t stopping;
    _Atomic int32_t audio_live;
    uint32_t sample_rate;
    uint32_t target_fill;
    int32_t headless;
    int32_t had_live;
    uint64_t pull_ctx;
    AudioUnit unit;
#if TARGET_OS_IPHONE
    void *notif_queue;
    void *int_observer;
    void *route_observer;
#endif
} FletchAudioCtx;

static OSStatus fletch_ios_au_render_cb(
    void *in_ref_con,
    AudioUnitRenderActionFlags *io_action_flags,
    const AudioTimeStamp *in_time_stamp,
    UInt32 in_bus_number,
    UInt32 in_number_frames,
    AudioBufferList *io_data
) {
    (void)io_action_flags;
    (void)in_time_stamp;
    (void)in_bus_number;
    if (io_data == NULL || io_data->mNumberBuffers == 0u || io_data->mBuffers[0].mData == NULL || in_number_frames == 0u) {
        return noErr;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)in_ref_con;
    float *out = (float *)io_data->mBuffers[0].mData;
    uint32_t max_f = (uint32_t)(io_data->mBuffers[0].mDataByteSize / (2u * sizeof(float)));
    uint32_t n = in_number_frames < max_f ? in_number_frames : max_f;
    if (n == 0u) {
        return noErr;
    }
    if (ac == NULL || atomic_load_explicit(&ac->stopping, memory_order_acquire)) {
        memset(out, 0, (size_t)n * 2u * sizeof(float));
        return noErr;
    }
    (void)fletch_spsc_pop(&ac->spsc, out, n);
    return noErr;
}

static void fletch_ios_close_unit(FletchAudioCtx *ac) {
    if (ac->unit != NULL) {
        (void)AudioOutputUnitStop(ac->unit);
        (void)AudioUnitUninitialize(ac->unit);
        (void)AudioComponentInstanceDispose(ac->unit);
        ac->unit = NULL;
    }
    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
}

static int fletch_ios_open_unit(FletchAudioCtx *ac) {
    AudioComponentDescription desc;
    memset(&desc, 0, sizeof(desc));
    desc.componentType = kAudioUnitType_Output;
#if TARGET_OS_IPHONE
    desc.componentSubType = kAudioUnitSubType_RemoteIO;
#else
    desc.componentSubType = kAudioUnitSubType_DefaultOutput;
#endif
    desc.componentManufacturer = kAudioUnitManufacturer_Apple;
    AudioComponent comp = AudioComponentFindNext(NULL, &desc);
    if (comp == NULL) {
        return 0;
    }
    AudioUnit unit = NULL;
    if (AudioComponentInstanceNew(comp, &unit) != noErr || unit == NULL) {
        return 0;
    }
    AudioStreamBasicDescription fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.mSampleRate = (Float64)ac->sample_rate;
    fmt.mFormatID = kAudioFormatLinearPCM;
    fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    fmt.mBytesPerPacket = 8u;
    fmt.mFramesPerPacket = 1u;
    fmt.mBytesPerFrame = 8u;
    fmt.mChannelsPerFrame = 2u;
    fmt.mBitsPerChannel = 32u;

    AURenderCallbackStruct cb;
    cb.inputProc = fletch_ios_au_render_cb;
    cb.inputProcRefCon = ac;

    if (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0u, &fmt, sizeof(fmt)) != noErr ||
        AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0u, &cb, sizeof(cb)) != noErr ||
        AudioUnitInitialize(unit) != noErr ||
        AudioOutputUnitStart(unit) != noErr) {
        (void)AudioOutputUnitStop(unit);
        (void)AudioUnitUninitialize(unit);
        (void)AudioComponentInstanceDispose(unit);
        return 0;
    }
    ac->unit = unit;
    atomic_store_explicit(&ac->audio_live, 1, memory_order_release);
    return 1;
}

static void *fletch_ios_audio_pull_worker(void *arg) {
    FletchAudioCtx *ac = (FletchAudioCtx *)arg;
    (void)pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    (void)fletch_audio_ftz_enter();
    struct timespec idle_slp = { .tv_sec = 0, .tv_nsec = 2000000L };
    struct timespec busy_slp = { .tv_sec = 0, .tv_nsec = 500000L };
    while (!atomic_load_explicit(&ac->stopping, memory_order_acquire)) {
        uint32_t q = fletch_spsc_queued(&ac->spsc);
        if (q < ac->target_fill && fletch_ios_audio_pull_cb != NULL) {
            uint32_t want = ac->target_fill - q;
            if (want > 1024u) want = 1024u;
            float *dst = NULL;
            uint32_t span = fletch_spsc_write_span(&ac->spsc, want, &dst);
            if (span > 0u && dst != NULL) {
                uint32_t got = fletch_ios_audio_pull_cb(ac->pull_ctx, dst, (size_t)span * 2u);
                if (got > 0u) {
                    if (got > span) got = span;
                    fletch_spsc_commit_write(&ac->spsc, got);
                    if (got == span && q + got < ac->target_fill) {
                        continue;
                    }
                } else {
                    (void)nanosleep(&busy_slp, NULL);
                }
            } else {
                (void)nanosleep(&idle_slp, NULL);
            }
        } else {
            (void)nanosleep(&idle_slp, NULL);
        }
    }
    return NULL;
}

uint64_t fletch_ios_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = (sample_rate == 0u) ? 48000u : sample_rate;
    FletchAudioCtx *ac = (FletchAudioCtx *)fletch_aligned64_calloc(sizeof(FletchAudioCtx));
    if (ac == NULL) {
        return 0u;
    }
    atomic_init(&ac->stopping, 0);
    atomic_init(&ac->audio_live, 0);
    atomic_init(&ac->pull_started, 0);
    ac->sample_rate = sr;
    ac->headless = headless_null;
    uint32_t usable_cap = headless_null ? sr : 4096u;
    ac->target_fill = (usable_cap < 1024u) ? (usable_cap / 2u) : 1024u;
    if (ac->target_fill < 128u) ac->target_fill = usable_cap;
    if (!fletch_spsc_init(&ac->spsc, usable_cap)) {
        fletch_aligned64_free(ac);
        return 0u;
    }
    if (!headless_null) {
        if (fletch_ios_open_unit(ac)) {
            ac->had_live = 1;
#if TARGET_OS_IPHONE
            NSOperationQueue *nq = [[NSOperationQueue alloc] init];
            nq.maxConcurrentOperationCount = 1;
            NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
            id intObs = [nc addObserverForName:@"AVAudioSessionInterruptionNotification"
                                        object:nil
                                         queue:nq
                                    usingBlock:^(NSNotification *note) {
                if (atomic_load_explicit(&ac->stopping, memory_order_acquire) || !ac->had_live) {
                    return;
                }
                id rawType = note.userInfo[@"AVAudioSessionInterruptionTypeKey"];
                if ([rawType respondsToSelector:@selector(unsignedIntegerValue)]) {
                    NSUInteger kind = [rawType unsignedIntegerValue];
                    if (kind == 1u) {
                        if (ac->unit != NULL) {
                            (void)AudioOutputUnitStop(ac->unit);
                        }
                        atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
                    } else if (kind == 0u) {
                        if (ac->unit != NULL && AudioOutputUnitStart(ac->unit) == noErr) {
                            atomic_store_explicit(&ac->audio_live, 1, memory_order_release);
                        } else {
                            fletch_ios_close_unit(ac);
                            fletch_spsc_clear_consumer(&ac->spsc);
                            (void)fletch_ios_open_unit(ac);
                        }
                    }
                }
            }];
            id routeObs = [nc addObserverForName:@"AVAudioSessionRouteChangeNotification"
                                          object:nil
                                           queue:nq
                                      usingBlock:^(NSNotification *note) {
                (void)note;
                if (atomic_load_explicit(&ac->stopping, memory_order_acquire) || !ac->had_live) {
                    return;
                }
                fletch_ios_close_unit(ac);
                fletch_spsc_clear_consumer(&ac->spsc);
                (void)fletch_ios_open_unit(ac);
            }];
            ac->notif_queue = (void *)CFBridgingRetain(nq);
            ac->int_observer = (void *)CFBridgingRetain(intObs);
            ac->route_observer = (void *)CFBridgingRetain(routeObs);
#endif
        }
    }
    return (uint64_t)(uintptr_t)ac;
}

int32_t fletch_ios_audio_start_pull(uint64_t handle, uint64_t ctx) {
    if (handle == 0u || ctx == 0u || fletch_ios_audio_pull_cb == NULL) {
        return 0;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    int expected = 0;
    if (!atomic_compare_exchange_strong_explicit(&ac->pull_started, &expected, 1, memory_order_acq_rel, memory_order_acquire)) {
        return 1;
    }
    ac->pull_ctx = ctx;
    if (pthread_create(&ac->pull_worker, NULL, fletch_ios_audio_pull_worker, ac) == 0) {
        return 1;
    }
    ac->pull_ctx = 0u;
    atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    return 0;
}

void fletch_ios_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    atomic_store_explicit(&ac->stopping, 1, memory_order_release);
#if TARGET_OS_IPHONE
    NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
    if (ac->int_observer != NULL) {
        [nc removeObserver:(__bridge id)ac->int_observer];
    }
    if (ac->route_observer != NULL) {
        [nc removeObserver:(__bridge id)ac->route_observer];
    }
    if (ac->notif_queue != NULL) {
        NSOperationQueue *nq = (__bridge NSOperationQueue *)ac->notif_queue;
        [nq waitUntilAllOperationsAreFinished];
    }
#endif
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        (void)pthread_join(ac->pull_worker, NULL);
        atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    }
    fletch_ios_close_unit(ac);
#if TARGET_OS_IPHONE
    if (ac->int_observer != NULL) {
        CFBridgingRelease(ac->int_observer);
        ac->int_observer = NULL;
    }
    if (ac->route_observer != NULL) {
        CFBridgingRelease(ac->route_observer);
        ac->route_observer = NULL;
    }
    if (ac->notif_queue != NULL) {
        CFBridgingRelease(ac->notif_queue);
        ac->notif_queue = NULL;
    }
#endif
    fletch_spsc_destroy(&ac->spsc);
    fletch_aligned64_free(ac);
}

int32_t fletch_ios_audio_is_live(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    return atomic_load_explicit(&ac->audio_live, memory_order_acquire);
}

uint32_t fletch_ios_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        return 0u;
    }
    if (!ac->headless && ac->had_live && !atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
        return 0u;
    }
    size_t req_sz = sample_count / 2u;
    uint32_t req_frames = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_spsc_push(&ac->spsc, pcm, req_frames);
}

uint32_t fletch_ios_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    if (!ac->headless) {
        return 0u;
    }
    size_t req_sz = sample_count / 2u;
    uint32_t req_frames = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_spsc_pop(&ac->spsc, out_pcm, req_frames);
}

uint32_t fletch_ios_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) {
        return 0u;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    if (!ac->headless && ac->had_live && !atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
        return 0u;
    }
    return fletch_spsc_queued(&ac->spsc);
}

static void fletch_ios_stop_haptic_player(id __strong *slot) {
    if (@available(iOS 14.0, macOS 11.0, *)) {
        id<CHHapticPatternPlayer> pl = (id<CHHapticPatternPlayer>)(*slot);
        if (pl != nil) {
            NSError *stopErr = nil;
            @try { [pl stopAtTime:CHHapticTimeImmediate error:&stopErr]; } @catch (NSException *ignored) { (void)ignored; }
            (void)stopErr;
            *slot = nil;
        }
    }
}

static void fletch_ios_clear_haptic_slot(FletchIosCtx *ctx, int hi) {
    if (@available(iOS 14.0, macOS 11.0, *)) {
        fletch_ios_stop_haptic_player(&ctx->hapticPlayersL[hi]);
        fletch_ios_stop_haptic_player(&ctx->hapticPlayersR[hi]);
        CHHapticEngine *el = (CHHapticEngine *)ctx->hapticEnginesL[hi];
        CHHapticEngine *er = (CHHapticEngine *)ctx->hapticEnginesR[hi];
        if (el != nil) {
            @try { [el stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
            ctx->hapticEnginesL[hi] = nil;
        }
        if (er != nil) {
            @try { [er stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
            ctx->hapticEnginesR[hi] = nil;
        }
        ctx->hapticControllers[hi] = nil;
        ctx->hapticUsingDefault[hi] = NO;
    }
}

static int32_t fletch_ios_play_haptic_on(FletchIosCtx *ctx, uint32_t pad, int side, float mag, float sharpness, float dur) {
    if (@available(iOS 14.0, macOS 11.0, *)) {
        CHHapticEngine *eng = (CHHapticEngine *)(side == 0 ? ctx->hapticEnginesL[pad] : ctx->hapticEnginesR[pad]);
        if (eng == nil) return 0;
        id __strong *playerSlot = side == 0 ? &ctx->hapticPlayersL[pad] : &ctx->hapticPlayersR[pad];
        fletch_ios_stop_haptic_player(playerSlot);
        @try {
            NSError *err = nil;
            [eng startAndReturnError:&err];
            if (err != nil) return 0;
            CHHapticEventParameter *ip = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:mag];
            CHHapticEventParameter *sp = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:sharpness];
            CHHapticEvent *ev = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous parameters:@[ip, sp] relativeTime:0.0 duration:(NSTimeInterval)dur];
            CHHapticPattern *pat = [[CHHapticPattern alloc] initWithEvents:@[ev] parameters:@[] error:&err];
            if (err != nil || pat == nil) return 0;
            id<CHHapticPatternPlayer> player = [eng createPlayerWithPattern:pat error:&err];
            if (err != nil || player == nil) return 0;
            [player startAtTime:CHHapticTimeImmediate error:&err];
            if (err == nil) {
                *playerSlot = player;
                return 1;
            }
        } @catch (NSException *ignored) {
            (void)ignored;
        }
    }
    return 0;
}

int32_t fletch_ios_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
    if (handle == 0u || pad >= 4u) return 0;
    @autoreleasepool {
        if (@available(iOS 14.0, macOS 11.0, *)) {
            FletchIosCtx *ctx = (__bridge FletchIosCtx *)(void *)(uintptr_t)handle;
            NSArray<GCController *> *controllers = [GCController controllers];
            for (int hi = 0; hi < 4; hi++) {
                id cached = ctx->hapticControllers[hi];
                if (cached == nil) continue;
                BOOL alive = NO;
                for (GCController *c in controllers) {
                    if (c.extendedGamepad != nil && c == cached) { alive = YES; break; }
                }
                if (!alive) fletch_ios_clear_haptic_slot(ctx, hi);
            }
            uint32_t idx = 0u;
            GCController *target = nil;
            for (GCController *ctrl in controllers) {
                if (ctrl.extendedGamepad == nil) continue;
                if (idx == pad) { target = ctrl; break; }
                idx += 1u;
            }
            if (target == nil || target.haptics == nil) return 0;
            if (ctx->hapticControllers[pad] != target) {
                fletch_ios_clear_haptic_slot(ctx, (int)pad);
                int oldSlot = -1;
                for (int hi = 0; hi < 4; hi++) {
                    if (hi != (int)pad && ctx->hapticControllers[hi] == target) { oldSlot = hi; break; }
                }
                if (oldSlot >= 0) {
                    ctx->hapticEnginesL[pad] = ctx->hapticEnginesL[oldSlot];
                    ctx->hapticEnginesR[pad] = ctx->hapticEnginesR[oldSlot];
                    ctx->hapticPlayersL[pad] = ctx->hapticPlayersL[oldSlot];
                    ctx->hapticPlayersR[pad] = ctx->hapticPlayersR[oldSlot];
                    ctx->hapticUsingDefault[pad] = ctx->hapticUsingDefault[oldSlot];
                    ctx->hapticEnginesL[oldSlot] = nil;
                    ctx->hapticEnginesR[oldSlot] = nil;
                    ctx->hapticPlayersL[oldSlot] = nil;
                    ctx->hapticPlayersR[oldSlot] = nil;
                    ctx->hapticControllers[oldSlot] = nil;
                    ctx->hapticUsingDefault[oldSlot] = NO;
                }
                ctx->hapticControllers[pad] = target;
            }
            float lm = isfinite(left_motor) ? (left_motor < 0.0f ? 0.0f : (left_motor > 1.0f ? 1.0f : left_motor)) : 0.0f;
            float rm = isfinite(right_motor) ? (right_motor < 0.0f ? 0.0f : (right_motor > 1.0f ? 1.0f : right_motor)) : 0.0f;
            float dur = isfinite(duration_sec) ? (duration_sec < 0.0f ? 0.0f : (duration_sec > 60.0f ? 60.0f : duration_sec)) : 0.0f;
            if (dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) {
                fletch_ios_stop_haptic_player(&ctx->hapticPlayersL[pad]);
                fletch_ios_stop_haptic_player(&ctx->hapticPlayersR[pad]);
                return 1;
            }
            if (ctx->hapticUsingDefault[pad]) {
                float mag = lm > rm ? lm : rm;
                float sharp = rm > lm ? 0.65f : 0.30f;
                return fletch_ios_play_haptic_on(ctx, pad, 0, mag, sharp, dur);
            }
            int32_t played = 0;
            for (int side = 0; side < 2; side++) {
                float mag = side == 0 ? lm : rm;
                if (mag <= 0.0f) {
                    fletch_ios_stop_haptic_player(side == 0 ? &ctx->hapticPlayersL[pad] : &ctx->hapticPlayersR[pad]);
                    continue;
                }
                CHHapticEngine *eng = (CHHapticEngine *)(side == 0 ? ctx->hapticEnginesL[pad] : ctx->hapticEnginesR[pad]);
                if (eng == nil) {
                    GCHapticsLocality loc = side == 0 ? GCHapticsLocalityLeftHandle : GCHapticsLocalityRightHandle;
                    eng = [target.haptics createEngineWithLocality:loc];
                    if (eng == nil) continue;
                    eng.resetHandler = ^{};
                    eng.stoppedHandler = ^(CHHapticEngineStoppedReason reason) { (void)reason; };
                    if (side == 0) ctx->hapticEnginesL[pad] = eng;
                    else ctx->hapticEnginesR[pad] = eng;
                }
                if (fletch_ios_play_haptic_on(ctx, pad, side, mag, (side == 0 ? 0.25f : 0.75f), dur)) {
                    played = 1;
                }
            }
            if (played == 0) {
                fletch_ios_clear_haptic_slot(ctx, (int)pad);
                ctx->hapticControllers[pad] = target;
                CHHapticEngine *defEng = [target.haptics createEngineWithLocality:GCHapticsLocalityDefault];
                if (defEng != nil) {
                    defEng.resetHandler = ^{};
                    defEng.stoppedHandler = ^(CHHapticEngineStoppedReason reason) { (void)reason; };
                    ctx->hapticEnginesL[pad] = defEng;
                    ctx->hapticUsingDefault[pad] = YES;
                    float mag = lm > rm ? lm : rm;
                    float sharp = rm > lm ? 0.65f : 0.30f;
                    played = fletch_ios_play_haptic_on(ctx, pad, 0, mag, sharp, dur);
                }
            }
            return played;
        }
        (void)pad; (void)left_motor; (void)right_motor; (void)duration_sec;
        return 0;
    }
}

uint32_t fletch_ios_poll_gamepads(FletchIosGamepad *out_pads, size_t cap) {
    if (out_pads == NULL || cap == 0u) {
        return 0u;
    }
    size_t max_pads = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_pads * sizeof(FletchIosGamepad));
    @autoreleasepool {
        NSArray<GCController *> *controllers = [GCController controllers];
        uint32_t count = 0u;
        for (GCController *ctrl in controllers) {
            if ((size_t)count >= max_pads) {
                break;
            }
            GCExtendedGamepad *gp = ctrl.extendedGamepad;
            if (gp == nil) {
                continue;
            }
            FletchIosGamepad *dst = &out_pads[count];
            dst->connected = 1u;
            NSString *vendor = ctrl.vendorName != nil ? ctrl.vendorName : @"GameController";
            const char *cstr = [vendor UTF8String];
            if (cstr != NULL) {
                size_t total = strlen(cstr);
                size_t len = fletch_ios_utf8_trunc_len(cstr, total, 63u);
                if (len > 0u) memcpy(dst->name, cstr, len);
                dst->name[len] = 0u;
            }
            dst->buttons[0] = gp.buttonA.pressed ? 1u : 0u;
            dst->buttons[1] = gp.buttonB.pressed ? 1u : 0u;
            dst->buttons[2] = gp.buttonX.pressed ? 1u : 0u;
            dst->buttons[3] = gp.buttonY.pressed ? 1u : 0u;
            dst->buttons[4] = gp.leftShoulder.pressed ? 1u : 0u;
            dst->buttons[5] = gp.rightShoulder.pressed ? 1u : 0u;
            if (gp.buttonOptions != nil) {
                dst->buttons[6] = gp.buttonOptions.pressed ? 1u : 0u;
            }
            dst->buttons[7] = gp.buttonMenu.pressed ? 1u : 0u;
            if (gp.buttonHome != nil) {
                dst->buttons[8] = gp.buttonHome.pressed ? 1u : 0u;
            }
            if (gp.leftThumbstickButton != nil) {
                dst->buttons[9] = gp.leftThumbstickButton.pressed ? 1u : 0u;
            }
            if (gp.rightThumbstickButton != nil) {
                dst->buttons[10] = gp.rightThumbstickButton.pressed ? 1u : 0u;
            }
            dst->buttons[11] = gp.dpad.up.pressed ? 1u : 0u;
            dst->buttons[12] = gp.dpad.right.pressed ? 1u : 0u;
            dst->buttons[13] = gp.dpad.down.pressed ? 1u : 0u;
            dst->buttons[14] = gp.dpad.left.pressed ? 1u : 0u;
            dst->buttons[15] = 0u;
            dst->axes[0] = gp.leftThumbstick.xAxis.value;
            dst->axes[1] = -gp.leftThumbstick.yAxis.value;
            dst->axes[2] = gp.rightThumbstick.xAxis.value;
            dst->axes[3] = -gp.rightThumbstick.yAxis.value;
            dst->axes[4] = gp.leftTrigger.value;
            dst->axes[5] = gp.rightTrigger.value;
            count += 1u;
        }
        return count;
    }
}

static int32_t fletch_ios_is_safe_url(const char *url) {
    if (url == NULL) return 0;
    size_t n = strnlen(url, 2049u);
    if (n == 0u || n > 2048u) return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)url[i];
        if (b <= 0x20u || b == 0x7Fu || b == '"' || b == '\'' || b == '`') return 0;
    }
    if (n > 7u && strncasecmp(url, "http://", 7u) == 0) return 1;
    if (n > 8u && strncasecmp(url, "https://", 8u) == 0) return 1;
    if (n > 7u && strncasecmp(url, "mailto:", 7u) == 0) return 1;
    return 0;
}

static int32_t fletch_ios_is_safe_app_name(const char *name) {
    if (name == NULL) return 0;
    size_t n = strnlen(name, 129u);
    if (n == 0u || n > 128u) return 0;
    if ((n == 1u && name[0] == '.') || (n == 2u && name[0] == '.' && name[1] == '.')) return 0;
    if (name[0] == ' ' || name[n - 1u] == ' ') return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)name[i];
        int ok = (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9')
            || b == '.' || b == '_' || b == '-' || b == ' ';
        if (!ok) return 0;
    }
    return 1;
}

int32_t fletch_ios_clipboard_get(uint8_t *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
#if TARGET_OS_IPHONE
        NSString *s = [UIPasteboard generalPasteboard].string;
#else
        NSString *s = [[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
#endif
        if (s == nil) return 0;
        const char *utf8 = [s UTF8String];
        if (utf8 == NULL) return 0;
        size_t len = strlen(utf8);
        size_t cp = fletch_ios_utf8_trunc_len(utf8, len, cap);
        if (cp > 0u) memcpy(out_utf8, utf8, cp);
        return (cp > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)cp;
    }
}

int32_t fletch_ios_clipboard_set(const uint8_t *utf8, size_t len) {
    @autoreleasepool {
        NSString *s = @"";
        if (utf8 != NULL && len > 0u) {
            s = [[NSString alloc] initWithBytes:utf8 length:len encoding:NSUTF8StringEncoding];
            if (s == nil) return 0;
        }
#if TARGET_OS_IPHONE
        [UIPasteboard generalPasteboard].string = s;
        return 1;
#else
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        return [pb setString:s forType:NSPasteboardTypeString] ? 1 : 0;
#endif
    }
}

int32_t fletch_ios_shell_open_url(const char *url) {
    if (!fletch_ios_is_safe_url(url)) return 0;
    @autoreleasepool {
        NSString *s = [NSString stringWithUTF8String:url];
        if (s == nil) return 0;
        NSURL *u = [NSURL URLWithString:s];
        if (u == nil) return 0;
#if TARGET_OS_IPHONE
        UIApplication *app = [UIApplication sharedApplication];
        [app openURL:u options:@{} completionHandler:nil];
        return 1;
#else
        return [[NSWorkspace sharedWorkspace] openURL:u] ? 1 : 0;
#endif
    }
}

int32_t fletch_ios_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap) {
    if (!fletch_ios_is_safe_app_name(app_name) || out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        NSArray<NSString *> *dirs = NSSearchPathForDirectoriesInDomains(
            NSApplicationSupportDirectory,
            NSUserDomainMask,
            YES
        );
        if (dirs == nil || dirs.count == 0u) return 0;
        NSString *leaf = [NSString stringWithUTF8String:app_name];
        if (leaf == nil) return 0;
        NSString *full = [dirs[0] stringByAppendingPathComponent:leaf];
        const char *utf8 = [full UTF8String];
        if (utf8 == NULL) return 0;
        size_t len = strlen(utf8);
        if (len > cap) return 0;
        memcpy(out_utf8, utf8, len);
        return (int32_t)len;
    }
}
