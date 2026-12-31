#if !__has_feature(objc_arc)
#error "pkg/fletch_mac requires -fobjc-arc"
#endif

#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <CoreAudio/CoreAudio.h>
#import <Foundation/Foundation.h>
#import <GameController/GameController.h>
#import <CoreHaptics/CoreHaptics.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <dispatch/dispatch.h>
#include <TargetConditionals.h>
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

#include "fletch_mac.h"
#include "fletch_spsc_audio.h"

#define FLETCH_EV_CAP 512u
#define FLETCH_TEX_INIT_CAP 32u
#define FLETCH_RING_SLOTS 3

#define FLETCH_MTL_CTX FletchMacCtx
#define FLETCH_MTL_FN(name) fletch_mac_##name
#define FLETCH_MTL_IS_IOS 0

#define FLETCH_MTL_DECL_TYPES
#include "fletch_metal_core.inc"
#undef FLETCH_MTL_DECL_TYPES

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


@interface FletchMacCtx : NSObject <NSWindowDelegate> {
@public
    FLETCH_MTL_COMMON_IVARS
    NSWindow *window;
    NSView *metalView;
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
    uint32_t cursorId;
    __strong NSCursor *currentCursor;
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
    NSEventModifierFlags prevMods;

    FletchMacEvent events[FLETCH_EV_CAP];
    uint32_t evHead;
    uint32_t evTail;
    uint32_t evCount;

    char dropPaths[32][1024];
    uint32_t dropHead;
    uint32_t dropTail;
    uint32_t dropCount;

    char imePreedit[512];
    uint32_t imeCursor;
    uint8_t heldKeys[82];
    uint8_t cmdHeldKeys[82];
}
- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b;
- (void)pushDroppedFile:(const char *)utf8Path;
- (void)syncDrawableMetricsAndEmitResize;
@end

@interface FletchMetalView : NSView <NSTextInputClient> {
@public
    __weak FletchMacCtx *ctx;
    NSTrackingArea *trackingArea;
    NSMutableString *markedText;
    NSRange markedRange;
    NSRange selectedRange;
}
@end

static void fletch_mac_stop_haptic_player(id __strong *slot);

@implementation FletchMacCtx

- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b {
    if (kind == FLETCH_EV_MOUSE_MOVE && evCount > 0u) {
        uint32_t last = (evTail + FLETCH_EV_CAP - 1u) % FLETCH_EV_CAP;
        if (events[last].kind == FLETCH_EV_MOUSE_MOVE && events[last].code == code) {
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
    if (evCount >= FLETCH_EV_CAP) {
        if (kind == FLETCH_EV_MOUSE_MOVE) {
            return;
        }
        uint32_t dropIdx = FLETCH_EV_CAP;
        for (uint32_t k = 0u; k < evCount; k++) {
            uint32_t idx = (evHead + k) % FLETCH_EV_CAP;
            if (events[idx].kind == FLETCH_EV_MOUSE_MOVE) {
                dropIdx = k;
                break;
            }
        }
        if (dropIdx == FLETCH_EV_CAP) {
            return;
        }
        for (uint32_t k = dropIdx; k + 1u < evCount; k++) {
            uint32_t dst = (evHead + k) % FLETCH_EV_CAP;
            uint32_t src = (evHead + k + 1u) % FLETCH_EV_CAP;
            events[dst] = events[src];
        }
        evTail = (evTail + FLETCH_EV_CAP - 1u) % FLETCH_EV_CAP;
        evCount -= 1u;
    }
    FletchMacEvent ev;
    ev.kind = kind;
    ev.code = code;
    ev.a = a;
    ev.b = b;
    events[evTail] = ev;
    evTail = (evTail + 1u) % FLETCH_EV_CAP;
    evCount += 1u;
}

- (void)pushDroppedFile:(const char *)utf8Path {
    if (utf8Path == NULL || utf8Path[0] == '\0') {
        return;
    }
    if (dropCount >= 32u) {
        fprintf(stderr, "fletch_mac: dropped file queue full (32); skipping\n");
        return;
    }
    size_t n = strnlen(utf8Path, 1024u);
    if (n >= 1024u) {
        fprintf(stderr, "fletch_mac: dropped file path exceeds 1023 bytes; skipping\n");
        return;
    }
    memcpy(dropPaths[dropTail], utf8Path, n);
    dropPaths[dropTail][n] = '\0';
    dropTail = (dropTail + 1u) % 32u;
    dropCount += 1u;
}

- (BOOL)windowShouldClose:(NSWindow *)sender {
    (void)sender;
    [self pushEventKind:FLETCH_EV_CLOSE code:0u a:0.0f b:0.0f];
    return NO;
}

- (void)syncDrawableMetricsAndEmitResize {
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
    [self pushEventKind:FLETCH_EV_RESIZE code:0u a:(float)newW b:(float)newH];
}

- (void)windowDidResize:(NSNotification *)notification {
    (void)notification;
    [self syncDrawableMetricsAndEmitResize];
}

- (void)windowDidChangeBackingProperties:(NSNotification *)notification {
    (void)notification;
    [self syncDrawableMetricsAndEmitResize];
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
    for (uint32_t i = 0u; i < 82u; i++) {
        if (heldKeys[i] != 0u || cmdHeldKeys[i] != 0u) {
            [self pushEventKind:FLETCH_EV_KEY_UP code:i a:0.0f b:0.0f];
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
            [self pushEventKind:FLETCH_EV_KEY_UP code:kModMap[i].key a:0.0f b:0.0f];
            emittedDev = YES;
        }
    }
    if (!emittedDev) {
        if ((prevMods & NSEventModifierFlagShift) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:46u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagControl) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:48u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagOption) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:50u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagCommand) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:52u a:0.0f b:0.0f];
    }
    prevMods = 0;
    for (int hi = 0; hi < 4; hi++) {
        fletch_mac_stop_haptic_player(&hapticPlayersL[hi]);
        fletch_mac_stop_haptic_player(&hapticPlayersR[hi]);
    }
    if (cursorLocked) {
        CGAssociateMouseAndMouseCursorPosition(true);
        cursorLocked = NO;
    }
    if (cursorHidden) {
        [NSCursor unhide];
        cursorHidden = NO;
    }
    if (metalView != nil) {
        [metalView.inputContext discardMarkedText];
        if ([metalView conformsToProtocol:@protocol(NSTextInputClient)]) {
            [(id<NSTextInputClient>)metalView unmarkText];
        }
    }
}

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

@implementation FletchMetalView

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self != nil) {
        markedText = [[NSMutableString alloc] init];
        markedRange = NSMakeRange(NSNotFound, 0u);
        selectedRange = NSMakeRange(0u, 0u);
    }
    return self;
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (trackingArea != nil) {
        [self removeTrackingArea:trackingArea];
        trackingArea = nil;
    }
    NSTrackingAreaOptions opts =
        NSTrackingCursorUpdate |
        NSTrackingMouseEnteredAndExited |
        NSTrackingActiveInKeyWindow |
        NSTrackingInVisibleRect;
    trackingArea = [[NSTrackingArea alloc] initWithRect:NSZeroRect options:opts owner:self userInfo:nil];
    [self addTrackingArea:trackingArea];
}

- (BOOL)wantsUpdateLayer {
    return YES;
}

- (CALayer *)makeBackingLayer {
    CAMetalLayer *layer = [CAMetalLayer layer];
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    // Kept readable upfront so synchronous frame-1 readback and screen-grab work without a drawable transition;
    // mtl_ensure_layer_readable remains in fletch_metal_core.inc as a guard for external embedded layers.
    layer.framebufferOnly = NO;
    return layer;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

static void fletch_mac_emit_utf16_chars(FletchMacCtx *c, NSString *chars) {
    if (c == nil || chars == nil || chars.length == 0u) return;
    for (NSUInteger i = 0u; i < chars.length; i++) {
        unichar ch = [chars characterAtIndex:i];
        if (ch >= 0xD800u && ch <= 0xDBFFu && i + 1u < chars.length) {
            unichar lo = [chars characterAtIndex:i + 1u];
            if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                uint32_t cp = 0x10000u + (((uint32_t)(ch - 0xD800u) << 10) | (uint32_t)(lo - 0xDC00u));
                [c pushEventKind:FLETCH_EV_CHAR code:cp a:0.0f b:0.0f];
                i += 1u;
                continue;
            }
        }
        if (ch >= 32u && ch != 127u && (ch < 0xD800u || ch > 0xDFFFu) && (ch < 0xF700u || ch > 0xF8FFu)) {
            [c pushEventKind:FLETCH_EV_CHAR code:(uint32_t)ch a:0.0f b:0.0f];
        }
    }
}

static size_t fletch_mac_utf8_trunc_len(const char *s, size_t totalLen, size_t maxBytes) {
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

static uint32_t fletch_mac_utf8_snap_cursor(const char *s, size_t len, size_t cur) {
    size_t c = cur < len ? cur : len;
    while (c > 0u && c < len && (((uint8_t)s[c]) & 0xC0u) == 0x80u) {
        c -= 1u;
    }
    return (uint32_t)c;
}

- (NSPoint)toTopLeft:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    NSRect bounds = self.bounds;
    return NSMakePoint(loc.x, bounds.size.height - loc.y);
}

- (BOOL)performKeyEquivalent:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil || self.window == nil || self.window.firstResponder != self) {
        return NO;
    }
    if (event.type == NSEventTypeKeyDown && (event.modifierFlags & NSEventModifierFlagCommand) != 0) {
        int32_t key = map_mac_keycode(event.keyCode);
        if (key >= 0 && key < 82) {
            NSEventModifierFlags extra = event.modifierFlags & (NSEventModifierFlagControl | NSEventModifierFlagOption | NSEventModifierFlagShift);
            if (extra == 0 && (key == 16 || key == 7 || key == 12)) {
                return NO;
            }
            c->heldKeys[key] = 1u;
            c->cmdHeldKeys[key] = 1u;
            [c pushEventKind:(event.isARepeat ? FLETCH_EV_KEY_REPEAT : FLETCH_EV_KEY_DOWN)
                        code:(uint32_t)key
                           a:0.0f
                           b:0.0f];
            return YES;
        }
    }
    return NO;
}

- (void)keyDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    BOOL isCmdOrCtrl = (event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) != 0;
    if (!isCmdOrCtrl) {
        BOOL hadMarked = (markedText.length > 0u);
        [self interpretKeyEvents:@[event]];
        if (hadMarked || markedText.length > 0u) {
            return;
        }
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0 && key < 82) {
        c->heldKeys[key] = 1u;
        if ((event.modifierFlags & NSEventModifierFlagCommand) != 0) {
            c->cmdHeldKeys[key] = 1u;
        }
        if (event.isARepeat) {
            [c pushEventKind:FLETCH_EV_KEY_REPEAT code:(uint32_t)key a:0.0f b:0.0f];
        } else {
            [c pushEventKind:FLETCH_EV_KEY_DOWN code:(uint32_t)key a:0.0f b:0.0f];
        }
    }
}

- (void)doCommandBySelector:(SEL)selector {
    (void)selector;
}

- (void)insertText:(id)string replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    FletchMacCtx *c = ctx;
    NSString *text = [string isKindOfClass:[NSAttributedString class]]
        ? [(NSAttributedString *)string string]
        : (NSString *)string;
    [markedText setString:@""];
    markedRange = NSMakeRange(NSNotFound, 0u);
    selectedRange = NSMakeRange(0u, 0u);
    if (c != nil) {
        c->imePreedit[0] = '\0';
        c->imeCursor = 0u;
        fletch_mac_emit_utf16_chars(c, text);
    }
}

- (void)setMarkedText:(id)string selectedRange:(NSRange)selRange replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    FletchMacCtx *c = ctx;
    NSString *text = [string isKindOfClass:[NSAttributedString class]]
        ? [(NSAttributedString *)string string]
        : (NSString *)string;
    if (text == nil || text.length == 0u) {
        [self unmarkText];
        return;
    }
    [markedText setString:text];
    markedRange = NSMakeRange(0u, text.length);
    NSUInteger loc = selRange.location > text.length ? text.length : selRange.location;
    if (loc > 0u && loc < text.length) {
        unichar prev = [text characterAtIndex:(loc - 1u)];
        unichar cur = [text characterAtIndex:loc];
        if (prev >= 0xD800u && prev <= 0xDBFFu && cur >= 0xDC00u && cur <= 0xDFFFu) {
            loc -= 1u;
        }
    }
    NSUInteger len = selRange.length;
    if (len > text.length - loc) len = text.length - loc;
    selectedRange = NSMakeRange(loc, len);
    if (c != nil) {
        const char *utf8 = text.UTF8String;
        if (utf8 != NULL) {
            size_t total = strlen(utf8);
            size_t copied = fletch_mac_utf8_trunc_len(utf8, total, 511u);
            memcpy(c->imePreedit, utf8, copied);
            c->imePreedit[copied] = '\0';
            NSUInteger byteOff = [[text substringToIndex:loc] lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
            c->imeCursor = fletch_mac_utf8_snap_cursor(c->imePreedit, copied, (size_t)byteOff);
        } else {
            c->imePreedit[0] = '\0';
            c->imeCursor = 0u;
        }
    }
}

- (void)unmarkText {
    [markedText setString:@""];
    markedRange = NSMakeRange(NSNotFound, 0u);
    selectedRange = NSMakeRange(0u, 0u);
    FletchMacCtx *c = ctx;
    if (c != nil) {
        c->imePreedit[0] = '\0';
        c->imeCursor = 0u;
    }
}

- (BOOL)hasMarkedText {
    return markedText.length > 0u;
}

- (NSRange)markedRange {
    return markedText.length > 0u ? markedRange : NSMakeRange(NSNotFound, 0u);
}

- (NSRange)selectedRange {
    return selectedRange;
}

- (NSArray<NSAttributedStringKey> *)validAttributesForMarkedText {
    return @[];
}

- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    if (actualRange != NULL) *actualRange = NSMakeRange(NSNotFound, 0u);
    return nil;
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    (void)point;
    return 0u;
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    if (actualRange != NULL) *actualRange = NSMakeRange(0u, 0u);
    if (self.window == nil) return NSZeroRect;
    return [self.window convertRectToScreen:[self convertRect:NSMakeRect(0.0, 0.0, 0.0, 0.0) toView:nil]];
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    NSPasteboard *pb = [sender draggingPasteboard];
    if ([pb canReadObjectForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}]) {
        return NSDragOperationCopy;
    }
    return NSDragOperationNone;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    FletchMacCtx *c = ctx;
    if (c == nil) {
        return NO;
    }
    NSPasteboard *pb = [sender draggingPasteboard];
    NSArray<NSURL *> *urls = [pb readObjectsForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
    if (urls == nil || urls.count == 0u) {
        return NO;
    }
    for (NSURL *u in urls) {
        const char *p = u.fileSystemRepresentation;
        if (p != NULL && p[0] != '\0') {
            [c pushDroppedFile:p];
        }
    }
    return YES;
}

- (void)keyUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0) {
        if (key < 82) {
            c->heldKeys[key] = 0u;
            c->cmdHeldKeys[key] = 0u;
        }
        [c pushEventKind:FLETCH_EV_KEY_UP code:(uint32_t)key a:0.0f b:0.0f];
    }
}

- (void)flagsChanged:(NSEvent *)event {
    FletchMacCtx *c = ctx;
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
            [c pushEventKind:(down ? FLETCH_EV_KEY_DOWN : FLETCH_EV_KEY_UP) code:kModMap[i].key a:0.0f b:0.0f];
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
                [c pushEventKind:(down ? FLETCH_EV_KEY_DOWN : FLETCH_EV_KEY_UP) code:(uint32_t)key a:0.0f b:0.0f];
            }
        }
    }
    if ((prev & NSEventModifierFlagCommand) != 0 && (mods & NSEventModifierFlagCommand) == 0) {
        for (uint32_t i = 0u; i < 82u; i++) {
            if (c->cmdHeldKeys[i] != 0u) {
                [c pushEventKind:FLETCH_EV_KEY_UP code:i a:0.0f b:0.0f];
                c->cmdHeldKeys[i] = 0u;
                c->heldKeys[i] = 0u;
            }
        }
    }
}

- (void)mouseDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_DOWN code:0u a:(float)p.x b:(float)p.y];
}

- (void)mouseUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_UP code:0u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_DOWN code:1u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    if (!c->cursorLocked) [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_UP code:1u a:(float)p.x b:(float)p.y];
}

- (void)otherMouseDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:FLETCH_EV_MOUSE_DOWN code:btn a:(float)p.x b:(float)p.y];
}

- (void)otherMouseUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:FLETCH_EV_MOUSE_UP code:btn a:(float)p.x b:(float)p.y];
}

- (void)mouseMoved:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint localPt = [self convertPoint:event.locationInWindow fromView:nil];
    if (!c->cursorHidden && c->currentCursor != nil && NSPointInRect(localPt, self.bounds)) {
        [c->currentCursor set];
    }
    if (c->cursorLocked) {
        [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:1u a:(float)event.deltaX b:(float)event.deltaY];
    } else {
        NSPoint p = [self toTopLeft:event];
        [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    }
}

- (void)cursorUpdate:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil || c->cursorHidden) return;
    NSPoint localPt = [self convertPoint:event.locationInWindow fromView:nil];
    if (!NSPointInRect(localPt, self.bounds)) return;
    if (c->currentCursor != nil) {
        [c->currentCursor set];
    } else {
        [[NSCursor arrowCursor] set];
    }
}

- (void)mouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)rightMouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)scrollWheel:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    [c pushEventKind:FLETCH_EV_MOUSE_WHEEL
                code:0u
                   a:(float)event.scrollingDeltaX
                   b:(float)event.scrollingDeltaY];
}

@end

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
uint64_t fletch_mac_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = [[FletchMacCtx alloc] init];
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

uint64_t fletch_mac_window_create(const char *title, uint32_t w, uint32_t h) {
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

        FletchMacCtx *ctx = [[FletchMacCtx alloc] init];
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
        [view registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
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

void fletch_mac_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge_transfer FletchMacCtx *)(void *)(uintptr_t)handle;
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
        if (ctx->window != nil) {
            ctx->window.delegate = nil;
            [ctx->window close];
            ctx->window = nil;
        }
        if (ctx->metalView != nil) {
            ((FletchMetalView *)ctx->metalView)->ctx = nil;
            ctx->metalView = nil;
        }
        ctx->metalLayer = nil;
        ctx->offscreenTex = nil;
        ctx->depthTex = nil;
        ctx->whiteTex = nil;
        ctx->screenGrabTex = nil;
        if (@available(macOS 11.0, *)) {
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
        if (ctx->cursorLocked) {
            CGAssociateMouseAndMouseCursorPosition(true);
            ctx->cursorLocked = NO;
        }
        ctx->cursorUserHidden = NO;
        if (ctx->cursorHidden) {
            [NSCursor unhide];
            ctx->cursorHidden = NO;
        }
        ctx->queue = nil;
        ctx->device = nil;
    }
}

uint32_t fletch_mac_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    return (uint32_t)active_viewport_w(ctx);
}

uint32_t fletch_mac_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    return (uint32_t)active_viewport_h(ctx);
}

float fletch_mac_scale(uint64_t handle) {
    if (handle == 0u) return 1.0f;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    return ctx->scale;
}

static void fletch_mac_sync_cursor_visibility(FletchMacCtx *ctx) {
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

void fletch_mac_set_cursor_hidden(uint64_t handle, int32_t hidden) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->offscreen) return;
        ctx->cursorUserHidden = hidden != 0;
        fletch_mac_sync_cursor_visibility(ctx);
    }
}

void fletch_mac_set_cursor_locked(uint64_t handle, int32_t locked) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->offscreen) return;
        BOOL want = locked != 0;
        if (want != ctx->cursorLocked) {
            ctx->cursorLocked = want;
            CGAssociateMouseAndMouseCursorPosition(!want);
            fletch_mac_sync_cursor_visibility(ctx);
        }
    }
}

static NSCursor *fletch_mac_resolve_cursor(uint32_t cursor_id) {
    switch (cursor_id) {
        case 1u: return [NSCursor pointingHandCursor];
        case 2u: return [NSCursor IBeamCursor];
        case 3u: return [NSCursor crosshairCursor];
        case 4u: return [NSCursor resizeLeftRightCursor];
        case 5u: return [NSCursor resizeUpDownCursor];
        case 6u:
        case 7u: {
#if defined(__MAC_15_0) && __MAC_OS_X_VERSION_MAX_ALLOWED >= __MAC_15_0
            if (@available(macOS 15.0, *)) {
                NSCursorFrameResizePosition pos = (cursor_id == 6u)
                    ? NSCursorFrameResizePositionTopRight
                    : NSCursorFrameResizePositionTopLeft;
                return [NSCursor frameResizeCursorFromPosition:pos inDirections:NSCursorFrameResizeDirectionsAll];
            }
#endif
            return [NSCursor crosshairCursor];
        }
        case 8u: return [NSCursor openHandCursor];
        case 9u: return [NSCursor closedHandCursor];
        case 10u: return [NSCursor operationNotAllowedCursor];
        default: return [NSCursor arrowCursor];
    }
}

void fletch_mac_set_mouse_cursor(uint64_t handle, uint32_t cursor_id) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        NSCursor *cur = fletch_mac_resolve_cursor(cursor_id);
        ctx->cursorId = cursor_id;
        ctx->currentCursor = cur;
        if (!ctx->offscreen && !ctx->cursorHidden && cur != nil && ctx->window != nil && ctx->metalView != nil && [ctx->window isKeyWindow]) {
            NSPoint localPt = [ctx->metalView convertPoint:[ctx->window mouseLocationOutsideOfEventStream] fromView:nil];
            if (NSPointInRect(localPt, ctx->metalView.bounds)) {
                [cur set];
            }
        }
    }
}

void fletch_mac_toggle_fullscreen(uint64_t handle) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            [ctx->window toggleFullScreen:nil];
        }
    }
}

void fletch_mac_set_title(uint64_t handle, const char *title) {
    if (handle == 0u || title == NULL) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            NSString *ns = [NSString stringWithUTF8String:title];
            if (ns != nil) {
                ctx->window.title = ns;
            }
        }
    }
}

void fletch_mac_set_size(uint64_t handle, uint32_t w, uint32_t h) {
    if (handle == 0u || w == 0u || h == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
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

uint64_t fletch_mac_now_ns(void) {
    static mach_timebase_info_data_t info = {0, 0};
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        mach_timebase_info(&info);
    });
    if (info.denom == 0u) return 0u;
    uint64_t ticks = mach_absolute_time();
    return (uint64_t)(((__uint128_t)ticks * info.numer) / info.denom);
}

uint32_t fletch_mac_poll_events(uint64_t handle, FletchMacEvent *out_events, size_t cap) {
    if (handle == 0u) {
        return 0u;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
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
        if (out_events == NULL || cap == 0u) {
            return 0u;
        }
        uint32_t n = 0u;
        while (ctx->evCount > 0u && (size_t)n < cap) {
            out_events[n] = ctx->events[ctx->evHead];
            ctx->evHead = (ctx->evHead + 1u) % FLETCH_EV_CAP;
            ctx->evCount -= 1u;
            n += 1u;
        }
        return n;
    }
}

static uint64_t alloc_tex_slot(FletchMacCtx *ctx, id<MTLTexture> tex, uint32_t w, uint32_t h) {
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

__attribute__((weak_import)) extern uint32_t fletch_mac_audio_pull_cb(uint64_t ctx, float *out_pcm, size_t sample_count);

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
    int32_t route_listener_added;
    uint64_t pull_ctx;
    AudioUnit unit;
    void *route_queue;
    void *route_block;
} FletchAudioCtx;

static OSStatus fletch_mac_au_render_cb(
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

static void fletch_mac_close_unit(FletchAudioCtx *ac) {
    if (ac->unit != NULL) {
        (void)AudioOutputUnitStop(ac->unit);
        (void)AudioUnitUninitialize(ac->unit);
        (void)AudioComponentInstanceDispose(ac->unit);
        ac->unit = NULL;
    }
    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
}

static int fletch_mac_open_unit(FletchAudioCtx *ac) {
    AudioComponentDescription desc;
    memset(&desc, 0, sizeof(desc));
    desc.componentType = kAudioUnitType_Output;
    desc.componentSubType = kAudioUnitSubType_DefaultOutput;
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
    cb.inputProc = fletch_mac_au_render_cb;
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

static void *fletch_mac_audio_pull_worker(void *arg) {
    FletchAudioCtx *ac = (FletchAudioCtx *)arg;
    (void)pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    (void)fletch_audio_ftz_enter();
    struct timespec idle_slp = { .tv_sec = 0, .tv_nsec = 2000000L };
    struct timespec busy_slp = { .tv_sec = 0, .tv_nsec = 500000L };
    while (!atomic_load_explicit(&ac->stopping, memory_order_acquire)) {
        uint32_t q = fletch_spsc_queued(&ac->spsc);
        if (q < ac->target_fill && fletch_mac_audio_pull_cb != NULL) {
            uint32_t want = ac->target_fill - q;
            if (want > 1024u) want = 1024u;
            float *dst = NULL;
            uint32_t span = fletch_spsc_write_span(&ac->spsc, want, &dst);
            if (span > 0u && dst != NULL) {
                uint32_t got = fletch_mac_audio_pull_cb(ac->pull_ctx, dst, (size_t)span * 2u);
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

static AudioObjectPropertyAddress fletch_mac_default_out_prop(void) {
    AudioObjectPropertyAddress prop;
    prop.mSelector = kAudioHardwarePropertyDefaultOutputDevice;
    prop.mScope = kAudioObjectPropertyScopeGlobal;
    prop.mElement = (AudioObjectPropertyElement)0;
    return prop;
}

uint64_t fletch_mac_audio_create(uint32_t sample_rate, int32_t headless_null) {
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
        if (fletch_mac_open_unit(ac)) {
            ac->had_live = 1;
            dispatch_queue_t rq = dispatch_queue_create("dev.fletch.audio.route", DISPATCH_QUEUE_SERIAL);
            if (rq != NULL) {
                AudioObjectPropertyListenerBlock blk = ^(UInt32 inNumberAddresses, const AudioObjectPropertyAddress *inAddresses) {
                    (void)inNumberAddresses;
                    (void)inAddresses;
                    if (atomic_load_explicit(&ac->stopping, memory_order_acquire) || !ac->had_live) {
                        return;
                    }
                    fletch_mac_close_unit(ac);
                    fletch_spsc_clear_consumer(&ac->spsc);
                    (void)fletch_mac_open_unit(ac);
                };
                AudioObjectPropertyListenerBlock blk_copy = [blk copy];
                AudioObjectPropertyAddress prop = fletch_mac_default_out_prop();
                if (AudioObjectAddPropertyListenerBlock(kAudioObjectSystemObject, &prop, rq, blk_copy) == noErr) {
                    ac->route_queue = (void *)CFBridgingRetain(rq);
                    ac->route_block = (void *)CFBridgingRetain(blk_copy);
                    ac->route_listener_added = 1;
                }
            }
        }
    }
    return (uint64_t)(uintptr_t)ac;
}

int32_t fletch_mac_audio_start_pull(uint64_t handle, uint64_t ctx) {
    if (handle == 0u || ctx == 0u || fletch_mac_audio_pull_cb == NULL) {
        return 0;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    int expected = 0;
    if (!atomic_compare_exchange_strong_explicit(&ac->pull_started, &expected, 1, memory_order_acq_rel, memory_order_acquire)) {
        return 1;
    }
    ac->pull_ctx = ctx;
    if (pthread_create(&ac->pull_worker, NULL, fletch_mac_audio_pull_worker, ac) == 0) {
        return 1;
    }
    ac->pull_ctx = 0u;
    atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    return 0;
}

void fletch_mac_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    atomic_store_explicit(&ac->stopping, 1, memory_order_release);
    if (ac->route_listener_added && ac->route_queue != NULL && ac->route_block != NULL) {
        AudioObjectPropertyAddress prop = fletch_mac_default_out_prop();
        dispatch_queue_t rq = (__bridge dispatch_queue_t)ac->route_queue;
        AudioObjectPropertyListenerBlock blk = (__bridge AudioObjectPropertyListenerBlock)ac->route_block;
        (void)AudioObjectRemovePropertyListenerBlock(kAudioObjectSystemObject, &prop, rq, blk);
        dispatch_sync(rq, ^{});
        ac->route_listener_added = 0;
    }
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        (void)pthread_join(ac->pull_worker, NULL);
        atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    }
    fletch_mac_close_unit(ac);
    if (ac->route_block != NULL) {
        CFBridgingRelease(ac->route_block);
        ac->route_block = NULL;
    }
    if (ac->route_queue != NULL) {
        CFBridgingRelease(ac->route_queue);
        ac->route_queue = NULL;
    }
    fletch_spsc_destroy(&ac->spsc);
    fletch_aligned64_free(ac);
}

int32_t fletch_mac_audio_is_live(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    return atomic_load_explicit(&ac->audio_live, memory_order_acquire);
}

uint32_t fletch_mac_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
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

uint32_t fletch_mac_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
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

uint32_t fletch_mac_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) {
        return 0u;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    if (!ac->headless && ac->had_live && !atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
        return 0u;
    }
    return fletch_spsc_queued(&ac->spsc);
}

static void fletch_mac_stop_haptic_player(id __strong *slot) {
    if (@available(macOS 11.0, *)) {
        id<CHHapticPatternPlayer> pl = (id<CHHapticPatternPlayer>)(*slot);
        if (pl != nil) {
            NSError *stopErr = nil;
            @try { [pl stopAtTime:CHHapticTimeImmediate error:&stopErr]; } @catch (NSException *ignored) { (void)ignored; }
            (void)stopErr;
            *slot = nil;
        }
    }
}

static void fletch_mac_clear_haptic_slot(FletchMacCtx *ctx, int hi) {
    if (@available(macOS 11.0, *)) {
        fletch_mac_stop_haptic_player(&ctx->hapticPlayersL[hi]);
        fletch_mac_stop_haptic_player(&ctx->hapticPlayersR[hi]);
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

static int32_t fletch_mac_play_haptic_on(FletchMacCtx *ctx, uint32_t pad, int side, float mag, float sharpness, float dur) {
    if (@available(macOS 11.0, *)) {
        CHHapticEngine *eng = (CHHapticEngine *)(side == 0 ? ctx->hapticEnginesL[pad] : ctx->hapticEnginesR[pad]);
        if (eng == nil) return 0;
        id __strong *playerSlot = side == 0 ? &ctx->hapticPlayersL[pad] : &ctx->hapticPlayersR[pad];
        fletch_mac_stop_haptic_player(playerSlot);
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

int32_t fletch_mac_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
    if (handle == 0u || pad >= 4u) return 0;
    @autoreleasepool {
        if (@available(macOS 11.0, *)) {
            FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
            NSArray<GCController *> *controllers = [GCController controllers];
            for (int hi = 0; hi < 4; hi++) {
                id cached = ctx->hapticControllers[hi];
                if (cached == nil) continue;
                BOOL alive = NO;
                for (GCController *c in controllers) {
                    if (c.extendedGamepad != nil && c == cached) { alive = YES; break; }
                }
                if (!alive) fletch_mac_clear_haptic_slot(ctx, hi);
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
                fletch_mac_clear_haptic_slot(ctx, (int)pad);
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
                fletch_mac_stop_haptic_player(&ctx->hapticPlayersL[pad]);
                fletch_mac_stop_haptic_player(&ctx->hapticPlayersR[pad]);
                return 1;
            }
            if (ctx->hapticUsingDefault[pad]) {
                float mag = lm > rm ? lm : rm;
                float sharp = rm > lm ? 0.65f : 0.30f;
                return fletch_mac_play_haptic_on(ctx, pad, 0, mag, sharp, dur);
            }
            int32_t played = 0;
            for (int side = 0; side < 2; side++) {
                float mag = side == 0 ? lm : rm;
                if (mag <= 0.0f) {
                    fletch_mac_stop_haptic_player(side == 0 ? &ctx->hapticPlayersL[pad] : &ctx->hapticPlayersR[pad]);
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
                if (fletch_mac_play_haptic_on(ctx, pad, side, mag, (side == 0 ? 0.25f : 0.75f), dur)) {
                    played = 1;
                }
            }
            if (played == 0) {
                fletch_mac_clear_haptic_slot(ctx, (int)pad);
                ctx->hapticControllers[pad] = target;
                CHHapticEngine *defEng = [target.haptics createEngineWithLocality:GCHapticsLocalityDefault];
                if (defEng != nil) {
                    defEng.resetHandler = ^{};
                    defEng.stoppedHandler = ^(CHHapticEngineStoppedReason reason) { (void)reason; };
                    ctx->hapticEnginesL[pad] = defEng;
                    ctx->hapticUsingDefault[pad] = YES;
                    float mag = lm > rm ? lm : rm;
                    float sharp = rm > lm ? 0.65f : 0.30f;
                    played = fletch_mac_play_haptic_on(ctx, pad, 0, mag, sharp, dur);
                }
            }
            return played;
        }
        (void)pad; (void)left_motor; (void)right_motor; (void)duration_sec;
        return 0;
    }
}

uint32_t fletch_mac_poll_gamepads(FletchMacGamepad *out_pads, size_t cap) {
    if (out_pads == NULL || cap == 0u) {
        return 0u;
    }
    size_t max_pads = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_pads * sizeof(FletchMacGamepad));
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
            FletchMacGamepad *dst = &out_pads[count];
            dst->connected = 1u;
            NSString *vendor = ctrl.vendorName != nil ? ctrl.vendorName : @"GameController";
            const char *cstr = [vendor UTF8String];
            if (cstr != NULL) {
                size_t total = strlen(cstr);
                size_t len = fletch_mac_utf8_trunc_len(cstr, total, 63u);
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

static int32_t fletch_mac_is_safe_url(const char *url) {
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

static int32_t fletch_mac_is_safe_app_name(const char *name) {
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

int32_t fletch_mac_clipboard_get(uint8_t *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        NSString *s = [pb stringForType:NSPasteboardTypeString];
        if (s == nil) return 0;
        const char *utf8 = [s UTF8String];
        if (utf8 == NULL) return 0;
        size_t len = strlen(utf8);
        size_t cp = fletch_mac_utf8_trunc_len(utf8, len, cap);
        if (cp > 0u) memcpy(out_utf8, utf8, cp);
        return (cp > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)cp;
    }
}

int32_t fletch_mac_clipboard_set(const uint8_t *utf8, size_t len) {
    @autoreleasepool {
        NSString *s = @"";
        if (utf8 != NULL && len > 0u) {
            s = [[NSString alloc] initWithBytes:utf8 length:len encoding:NSUTF8StringEncoding];
            if (s == nil) return 0;
        }
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        return [pb setString:s forType:NSPasteboardTypeString] ? 1 : 0;
    }
}

static NSArray<NSString *> *fletch_mac_parse_filter_exts(const char *filter_spec) {
    if (filter_spec == NULL || filter_spec[0] == '\0') return nil;
    NSMutableArray<NSString *> *exts = [NSMutableArray array];
    NSString *spec = [NSString stringWithUTF8String:filter_spec];
    if (spec == nil) return nil;
    for (NSString *entry in [spec componentsSeparatedByString:@";"]) {
        NSRange bar = [entry rangeOfString:@"|"];
        if (bar.location == NSNotFound) continue;
        NSString *list = [entry substringFromIndex:bar.location + 1u];
        for (NSString *raw in [list componentsSeparatedByString:@","]) {
            NSString *ext = [raw stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
            if ([ext hasPrefix:@"*."]) ext = [ext substringFromIndex:2u];
            else if ([ext hasPrefix:@"."]) ext = [ext substringFromIndex:1u];
            if (ext.length > 0u && ![ext isEqualToString:@"*"]) {
                [exts addObject:ext];
            }
        }
    }
    return exts.count > 0u ? exts : nil;
}

int32_t fletch_mac_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        NSSavePanel *panel = is_save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
        if (!is_save) {
            NSOpenPanel *op = (NSOpenPanel *)panel;
            op.canChooseFiles = YES;
            op.canChooseDirectories = NO;
            op.allowsMultipleSelection = NO;
        }
        if (title != NULL && title[0] != '\0') {
            NSString *t = [NSString stringWithUTF8String:title];
            if (t != nil) panel.title = t;
        }
        if (default_dir != NULL && default_dir[0] != '\0') {
            NSString *d = [NSString stringWithUTF8String:default_dir];
            if (d != nil) panel.directoryURL = [NSURL fileURLWithPath:d isDirectory:YES];
        }
        if (is_save && default_name != NULL && default_name[0] != '\0') {
            NSString *fn = [NSString stringWithUTF8String:default_name];
            if (fn != nil) panel.nameFieldStringValue = fn;
        }
        NSArray<NSString *> *exts = fletch_mac_parse_filter_exts(filter_spec);
        if (exts != nil) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            panel.allowedFileTypes = exts;
#pragma clang diagnostic pop
        }
        NSModalResponse resp = [panel runModal];
        if (resp != NSModalResponseOK || panel.URL == nil) return 0;
        const char *path = panel.URL.fileSystemRepresentation;
        if (path == NULL) return 0;
        size_t len = strlen(path);
        if (len > cap) return 0;
        memcpy(out_utf8, path, len);
        return (int32_t)len;
    }
}

static NSLock *fletch_mac_dlg_lock(void) {
    static NSLock *lock = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ lock = [[NSLock alloc] init]; });
    return lock;
}

static int32_t g_fletch_mac_dlg_status = 0; // 0=Idle, 1=Pending, 2=Ready, 3=Cancelled
static char g_fletch_mac_dlg_path[4096];
static size_t g_fletch_mac_dlg_len = 0u;

int32_t fletch_mac_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
) {
    @autoreleasepool {
        NSLock *lock = fletch_mac_dlg_lock();
        [lock lock];
        if (g_fletch_mac_dlg_status == 1) {
            [lock unlock];
            return 0;
        }
        g_fletch_mac_dlg_status = 1;
        g_fletch_mac_dlg_len = 0u;
        g_fletch_mac_dlg_path[0] = '\0';
        [lock unlock];

        NSString *titleStr = (title != NULL && title[0] != '\0') ? [NSString stringWithUTF8String:title] : nil;
        NSString *dirStr = (default_dir != NULL && default_dir[0] != '\0') ? [NSString stringWithUTF8String:default_dir] : nil;
        NSString *nameStr = (is_save && default_name != NULL && default_name[0] != '\0') ? [NSString stringWithUTF8String:default_name] : nil;
        NSArray<NSString *> *exts = fletch_mac_parse_filter_exts(filter_spec);

        dispatch_async(dispatch_get_main_queue(), ^{
            @autoreleasepool {
                NSSavePanel *panel = is_save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
                if (!is_save) {
                    NSOpenPanel *op = (NSOpenPanel *)panel;
                    op.canChooseFiles = YES;
                    op.canChooseDirectories = NO;
                    op.allowsMultipleSelection = NO;
                }
                if (titleStr != nil) panel.title = titleStr;
                if (dirStr != nil) panel.directoryURL = [NSURL fileURLWithPath:dirStr isDirectory:YES];
                if (nameStr != nil) panel.nameFieldStringValue = nameStr;
                if (exts != nil) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                    panel.allowedFileTypes = exts;
#pragma clang diagnostic pop
                }
                [panel beginWithCompletionHandler:^(NSModalResponse resp) {
                    [lock lock];
                    if (resp == NSModalResponseOK && panel.URL != nil) {
                        const char *p = panel.URL.fileSystemRepresentation;
                        size_t n = (p != NULL) ? strlen(p) : 0u;
                        if (n > 0u && n < sizeof(g_fletch_mac_dlg_path)) {
                            memcpy(g_fletch_mac_dlg_path, p, n);
                            g_fletch_mac_dlg_path[n] = '\0';
                            g_fletch_mac_dlg_len = n;
                            g_fletch_mac_dlg_status = 2;
                        } else {
                            if (n >= sizeof(g_fletch_mac_dlg_path)) {
                                NSLog(@"fletch_mac: selected file path length %zu exceeds buffer limit %zu", n, sizeof(g_fletch_mac_dlg_path) - 1u);
                            }
                            g_fletch_mac_dlg_status = 3;
                        }
                    } else {
                        g_fletch_mac_dlg_status = 3;
                    }
                    [lock unlock];
                }];
            }
        });
        return 1;
    }
}

int32_t fletch_mac_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len) {
    NSLock *lock = fletch_mac_dlg_lock();
    [lock lock];
    int32_t st = g_fletch_mac_dlg_status;
    int32_t wrote = 0;
    if (st == 2) {
        if (g_fletch_mac_dlg_len > cap) {
            NSLog(@"fletch_mac: selected file path length %zu exceeds buffer cap %zu", g_fletch_mac_dlg_len, cap);
            st = 3;
            wrote = -1;
        } else if (out_utf8 != NULL && g_fletch_mac_dlg_len > 0u) {
            memcpy(out_utf8, g_fletch_mac_dlg_path, g_fletch_mac_dlg_len);
            wrote = (int32_t)g_fletch_mac_dlg_len;
        }
        g_fletch_mac_dlg_status = 0;
        g_fletch_mac_dlg_len = 0u;
    } else if (st == 3) {
        g_fletch_mac_dlg_status = 0;
        g_fletch_mac_dlg_len = 0u;
    }
    [lock unlock];
    if (out_status != NULL && out_status_len > 0u) *out_status = st;
    return wrote;
}

int32_t fletch_mac_shell_open_url(const char *url) {
    if (!fletch_mac_is_safe_url(url)) return 0;
    @autoreleasepool {
        NSString *s = [NSString stringWithUTF8String:url];
        if (s == nil) return 0;
        NSURL *u = [NSURL URLWithString:s];
        if (u == nil) return 0;
        return [[NSWorkspace sharedWorkspace] openURL:u] ? 1 : 0;
    }
}

int32_t fletch_mac_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap) {
    if (!fletch_mac_is_safe_app_name(app_name) || out_utf8 == NULL || cap == 0u) return 0;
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

int32_t fletch_mac_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap) {
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->dropCount == 0u) return 0;
        const char *p = ctx->dropPaths[ctx->dropHead];
        size_t len = strnlen(p, 1023u);
        size_t cp = fletch_mac_utf8_trunc_len(p, len, cap);
        if (cp > 0u) memcpy(out_utf8, p, cp);
        ctx->dropHead = (ctx->dropHead + 1u) % 32u;
        ctx->dropCount -= 1u;
        return (int32_t)cp;
    }
}

int32_t fletch_mac_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len) {
    if (cursor_out != NULL && cursor_out_len > 0u) *cursor_out = 0u;
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        size_t len = strnlen(ctx->imePreedit, sizeof(ctx->imePreedit) - 1u);
        if (len == 0u) return 0;
        size_t cp = fletch_mac_utf8_trunc_len(ctx->imePreedit, len, cap);
        if (cp > 0u) memcpy(out_utf8, ctx->imePreedit, cp);
        if (cursor_out != NULL && cursor_out_len > 0u) {
            *cursor_out = fletch_mac_utf8_snap_cursor(ctx->imePreedit, cp, (size_t)ctx->imeCursor);
        }
        return (int32_t)cp;
    }
}
