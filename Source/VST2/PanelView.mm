// PanelView.mm
// The custom panel for TB SRV-2000: an original drawing laid out like the Roland SRV-2000's
// front panel, in the same frame as TB SDX-330 (half the 19" width, twice the 1U height,
// 1100 x 402, then the plugin strip). Black face, light lettering, the unit's orange INPUT
// knob and blue BALANCE knob (Service Notes parts list), its blue-green fluorescent display
// with six windows, green mode lamps, the 7-LED level meter and six up / down rocker
// switches. The TB electronic logo is where the maker's badge was.
//
// Top row:    INPUT, DIRECT / REVERB BALANCE (a rear-panel knob on the unit), the level
//             LEDs, then the display: mode lamps (REVERB, NON LNR, DELAY, EQ, FURTHER) and
//             the six windows with their legends.
// Bottom row: REVERB / NON LINEAR / DELAY, EQUALIZER, FURTHER, ROOM SIMULATE, WRITE,
//             INFINITE; Shift Buttons 1-6; BYPASS and POWER.
// Strip:      PARAMETERS drops a drawer over the face with a knob for every parameter;
//             ADD ON (with INFINITE, a rear-panel footswitch on the unit); MONO / STEREO
//             (true mono: one unit, as the hardware; true stereo: one unit per side), lit
//             on the engaged side; the memory's name.
//
// The rockers work as on the unit: press the top half to step up, the bottom half to
// step down; hold to repeat; pressed near the middle they run fast (the article's "two
// speeds"). They can also be dragged up / down, or turned with the scroll wheel.
//
// Cocoa, manual retain/release, and only APIs that exist in Mac OS X 10.8.5.
// Everything is drawn in code; no image files.

#import <Cocoa/Cocoa.h>

#include "Editor.h"
#include "Params.h"
#include "Memories.h"
#include "TBLogo.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

using namespace tbsrv;

namespace
{

// --- Geometry (flipped: y down) -------------------------------------------------------
const CGFloat kEarW = 30.0;

// Top row
const NSPoint kInKnob  = { 112.0, 172.0 };
const CGFloat kInR = 32.0;
const NSPoint kBalKnob = { 236.0, 172.0 };
const CGFloat kBalR = 28.0;
const NSRect  kMeterRect  = { { 296.0, 96.0 }, { 84.0, 140.0 } };
const NSRect  kWindowRect = { { 396.0, 88.0 }, { 658.0, 156.0 } };
const CGFloat kLampX = 414.0, kLampY0 = 112.0, kLampDy = 22.0;
const NSRect  kGlassRect  = { { 500.0, 98.0 }, { 544.0, 136.0 } };
const CGFloat kCellW = 26.0, kCellH = 46.0, kCellY = 120.0, kWinGap = 18.0;
const int     kWinChars[6] = { 2, 3, 3, 3, 3, 2 };
const CGFloat kLegendY = 184.0, kWinNumY = 108.0;

// Bottom row: buttons
const CGFloat kBtnW = 104.0, kBtnH = 40.0;
enum Btn { kBtnMode = 0, kBtnEq, kBtnFurther, kBtnRoomSim, kBtnWrite, kBtnInfinite, kBtnBypass, kBtnAddOn, kBtnMono, kBtnStereo, kNumBtns };
const NSRect kBtnRects[kNumBtns] = {
    { {  52.0, 266.0 }, { kBtnW, kBtnH } },     // REVERB / NON LNR / DELAY
    { { 168.0, 266.0 }, { kBtnW, kBtnH } },     // EQUALIZER
    { { 284.0, 266.0 }, { kBtnW, kBtnH } },     // FURTHER
    { {  52.0, 322.0 }, { kBtnW, kBtnH } },     // ROOM SIMULATE
    { { 168.0, 322.0 }, { kBtnW, kBtnH } },     // WRITE
    { { 284.0, 322.0 }, { kBtnW, kBtnH } },     // INFINITE
    { { 966.0, 266.0 }, { 92.0, kBtnH } },      // BYPASS
    { { 258.0, (CGFloat) kFaceHeight + 25.0 }, { 88.0, kBtnH } },    // ADD ON (strip)
    { { 366.0, (CGFloat) kFaceHeight + 25.0 }, { 80.0, kBtnH } },    // MONO (strip)
    { { 446.0, (CGFloat) kFaceHeight + 25.0 }, { 80.0, kBtnH } },    // STEREO (strip)
};
const char* const kBtnLine1[kNumBtns] = { "REVERB /", "EQUALIZER", "FURTHER", "ROOM", "WRITE", "INFINITE", "BYPASS", "ADD ON", "MONO", "STEREO" };
const char* const kBtnLine2[kNumBtns] = { "NON LNR / DELAY", "", "LEVEL", "SIMULATE", "", "", "", "", "", "" };
const bool kBtnHasLamp[kNumBtns] = { false, false, false, true, true, true, true, true, false, false };
const NSRect kPowerRect = { { 976.0, 322.0 }, { 72.0, 40.0 } };

// Rockers (Shift Buttons 1-6)
const CGFloat kRockX0 = 466.0, kRockDx = 88.0, kRockW = 50.0, kRockY = 276.0, kRockH = 80.0;
const char* const kRockNames[6] = { "MEMORY NO", "PRE DELAY", "REV TIME", "HF DAMP", "REV SEL", "OUTPUT" };

// Strip and drawer
const NSRect  kDrawerBtn = { { 44.0, (CGFloat) kFaceHeight + 22.0 }, { 196.0, 46.0 } };
const NSRect  kReadout   = { { 546.0, (CGFloat) kFaceHeight + 18.0 }, { 508.0, 54.0 } };
const NSRect  kDrawerRect = { { kEarW, 0.0 }, { (CGFloat) kEditorWidth - 2.0 * kEarW, (CGFloat) kFaceHeight } };
const CGFloat kSmallR = 15.0;
const double  kDropSeconds = 0.35;

// Drawer layout: rows, and columns in cells of 62 px (a half cell between sections)
struct DrawerItem { int param; int row; double col; };
const DrawerItem kDrawerItems[] = {
    { kMode, 0, 0 }, { kRoomSim, 0, 1 },
    { kPreDly, 0, 2.5 }, { kRevTime, 0, 3.5 }, { kHfDamp, 0, 4.5 }, { kRevSel, 0, 5.5 }, { kRevOut, 0, 6.5 },
    { kRD, 0, 8 }, { kAtkGain, 0, 9 }, { kAtkTime, 0, 10 }, { kED, 0, 11 }, { kErLvl, 0, 12 },
    { kNlPreDly, 1, 0 }, { kNlTime, 1, 1 }, { kGate, 1, 2 }, { kNlOut, 1, 3 },
    { kDlyFb, 1, 4.5 }, { kDlyTime, 1, 5.5 }, { kDlyOut, 1, 6.5 },
    { kInfinite, 1, 8 }, { kAddOn, 1, 9 }, { kStereo, 1, 10.5 },
    { kRHiQ, 2, 0 }, { kRHiF, 2, 1 }, { kRHiG, 2, 2 }, { kRMidQ, 2, 3.5 }, { kRMidF, 2, 4.5 }, { kRMidG, 2, 5.5 }, { kRLowF, 2, 7 }, { kRLowG, 2, 8 },
    { kNHiQ, 3, 0 }, { kNHiF, 3, 1 }, { kNHiG, 3, 2 }, { kNMidQ, 3, 3.5 }, { kNMidF, 3, 4.5 }, { kNMidG, 3, 5.5 }, { kNLowF, 3, 7 }, { kNLowG, 3, 8 },
};
const int kNumDrawerItems = (int) (sizeof (kDrawerItems) / sizeof (kDrawerItems[0]));
struct DrawerTitle { const char* text; int row; double col; };
const DrawerTitle kDrawerTitles[] = {
    { "MEMORY", 0, 0 }, { "REVERB", 0, 2.5 }, { "FURTHER LEVEL", 0, 8 },
    { "NON LINEAR", 1, 0 }, { "DELAY", 1, 4.5 }, { "INFINITE", 1, 8 }, { "INPUT", 1, 10.5 },
    { "EQ  (REVERB)   HI", 2, 0 }, { "MID", 2, 3.5 }, { "LOW", 2, 7 },
    { "EQ  (NON LINEAR / DELAY)   HI", 3, 0 }, { "MID", 3, 3.5 }, { "LOW", 3, 7 },
};
const int kNumDrawerTitles = (int) (sizeof (kDrawerTitles) / sizeof (kDrawerTitles[0]));
const CGFloat kDrawerX0 = 70.0, kDrawerCell = 62.0, kDrawerRow0 = 80.0, kDrawerDy = 92.0;

// Level LEDs (Volume Board D701-D707): +6 red, +3 yellow, the rest green
const double kMeterDb[7] = { 6.0, 3.0, 0.0, -3.0, -10.0, -20.0, -30.0 };
const char* const kMeterNames[7] = { "+6", "+3", "0", "-3", "-10", "-20", "-30" };

enum Disp { kDispUsual = 0, kDispEq, kDispFurther };

inline CGFloat valueAngle (CGFloat v) { return (CGFloat) ((-150.0 + 300.0 * v) * M_PI / 180.0); }
inline NSPoint polar (CGFloat cx, CGFloat cy, CGFloat r, CGFloat a) { return NSMakePoint (cx + r * std::sin (a), cy - r * std::cos (a)); }

NSColor* rgb (int r, int g, int b) { return [NSColor colorWithCalibratedRed: r / 255.0 green: g / 255.0 blue: b / 255.0 alpha: 1.0]; }
NSColor* rgba (int r, int g, int b, double a) { return [NSColor colorWithCalibratedRed: r / 255.0 green: g / 255.0 blue: b / 255.0 alpha: a]; }
NSColor* ink()      { return rgb (220, 220, 216); }
NSColor* dimInk()   { return rgb (130, 130, 126); }
NSColor* vfdOn()    { return rgb (96, 255, 214); }       // blue-green fluorescent
NSColor* vfdDim()   { return rgb (40, 120, 104); }
NSColor* vfdOff()   { return rgb (10, 27, 28); }
NSColor* lampGreen(){ return rgb (90, 255, 110); }
NSColor* lampRed()  { return rgb (255, 50, 36); }

NSFont* boldFont (CGFloat size)
{
    NSFont* f = [NSFont fontWithName: @"Helvetica-Bold" size: size];
    return f ? f : [NSFont boldSystemFontOfSize: size];
}
NSFont* italicBold (CGFloat size)
{
    NSFont* f = [NSFont fontWithName: @"Helvetica-BoldOblique" size: size];
    return f ? f : boldFont (size);
}
NSFont* monoFont (CGFloat size)
{
    NSFont* f = [NSFont fontWithName: @"Monaco" size: size];
    if (! f) f = [NSFont fontWithName: @"Courier-Bold" size: size];
    return f ? f : [NSFont userFixedPitchFontOfSize: size];
}

NSDictionary* textAttrs (NSFont* font, NSColor* color, CGFloat kern)
{
    return [NSDictionary dictionaryWithObjectsAndKeys:
              font, NSFontAttributeName, color, NSForegroundColorAttributeName,
              [NSNumber numberWithDouble: kern], NSKernAttributeName, nil];
}

void drawText (const char* s, NSFont* font, NSColor* color, CGFloat cx, CGFloat cy, CGFloat kern = 0.0)
{
    NSString* str = [NSString stringWithUTF8String: s];
    if (! str) return;
    NSDictionary* attrs = textAttrs (font, color, kern);
    const NSSize sz = [str sizeWithAttributes: attrs];
    [str drawAtPoint: NSMakePoint (cx - (sz.width - kern) * 0.5, cy - sz.height * 0.5) withAttributes: attrs];
}

void drawTextLeft (const char* s, NSFont* font, NSColor* color, CGFloat x, CGFloat cy, CGFloat kern = 0.0)
{
    NSString* str = [NSString stringWithUTF8String: s];
    if (! str) return;
    NSDictionary* attrs = textAttrs (font, color, kern);
    const NSSize sz = [str sizeWithAttributes: attrs];
    [str drawAtPoint: NSMakePoint (x, cy - sz.height * 0.5) withAttributes: attrs];
}

void line (CGFloat x0, CGFloat y0, CGFloat x1, CGFloat y1, CGFloat w)
{
    NSBezierPath* p = [NSBezierPath bezierPath];
    [p moveToPoint: NSMakePoint (x0, y0)];
    [p lineToPoint: NSMakePoint (x1, y1)];
    [p setLineWidth: w];
    [p stroke];
}

void glowFill (NSBezierPath* p, NSColor* c, CGFloat blur)
{
    [NSGraphicsContext saveGraphicsState];
    NSShadow* sh = [[[NSShadow alloc] init] autorelease];
    [sh setShadowOffset: NSMakeSize (0.0, 0.0)];
    [sh setShadowBlurRadius: blur];
    [sh setShadowColor: c];
    [sh set];
    [c set];
    [p fill];
    [NSGraphicsContext restoreGraphicsState];
}

void glowStroke (NSBezierPath* p, NSColor* c, CGFloat blur)
{
    [NSGraphicsContext saveGraphicsState];
    NSShadow* sh = [[[NSShadow alloc] init] autorelease];
    [sh setShadowOffset: NSMakeSize (0.0, 0.0)];
    [sh setShadowBlurRadius: blur];
    [sh setShadowColor: c];
    [sh set];
    [c set];
    [p stroke];
    [NSGraphicsContext restoreGraphicsState];
}

// 14-segment patterns: a b c d e f g1 g2 h i j k l m = bits 0..13
unsigned segPattern (char ch)
{
    if (ch >= 'a' && ch <= 'z') ch = (char) (ch - 'a' + 'A');
    switch (ch)
    {
        case '0': return 0x003F; case '1': return 0x0006; case '2': return 0x00DB; case '3': return 0x008F;
        case '4': return 0x00E6; case '5': return 0x00ED; case '6': return 0x00FD; case '7': return 0x0007;
        case '8': return 0x00FF; case '9': return 0x00EF;
        case 'A': return 0x00F7; case 'B': return 0x128F; case 'C': return 0x0039; case 'D': return 0x120F;
        case 'E': return 0x0079; case 'F': return 0x0071; case 'G': return 0x00BD; case 'H': return 0x00F6;
        case 'I': return 0x1209; case 'J': return 0x001E; case 'K': return 0x2470; case 'L': return 0x0038;
        case 'M': return 0x0536; case 'N': return 0x2136; case 'O': return 0x003F; case 'P': return 0x00F3;
        case 'Q': return 0x203F; case 'R': return 0x20F3; case 'S': return 0x00ED; case 'T': return 0x1201;
        case 'U': return 0x003E; case 'V': return 0x0C30; case 'W': return 0x2836; case 'X': return 0x2D00;
        case 'Y': return 0x1500; case 'Z': return 0x0C09;
        case '-': return 0x00C0; case '+': return 0x12C0; case '*': return 0x3FC0; case '/': return 0x0C00;
        case '?': return 0x1083;
        default:  return 0;
    }
}

// A window's text as cells: a '.' lights the dot of the character before it
struct Cells { char ch[8]; bool dot[8]; };

Cells toCells (const char* s, int n)
{
    Cells c;
    for (int k = 0; k < 8; ++k) { c.ch[k] = ' '; c.dot[k] = false; }
    char tmp[8]; bool dt[8];
    int m = 0;
    for (const char* p = s; *p && m < 8; ++p)
    {
        if (*p == '.' && m > 0) { dt[m - 1] = true; continue; }
        tmp[m] = *p; dt[m] = false; ++m;
    }
    // right-aligned in the window, as numbers are
    const int off = n - m;
    for (int k = 0; k < m; ++k)
        if (k + off >= 0 && k + off < n) { c.ch[k + off] = tmp[k]; c.dot[k + off] = dt[k]; }
    return c;
}

} // namespace

//==============================================================================
@interface TBSRV2000PanelView : NSView <NSTextFieldDelegate>
{
    EditorHost* host;
    float shown[kNumParams];
    float meterDb;
    NSTimer* timer;
    NSTimer* anim;
    NSTimer* repeatTimer;
    NSImage* backdrop;
    int disp;               // usual / EQ / further
    int eqFilter;           // EQ display: 0 HI, 1 MID, 2 LOW
    bool writeArmed;
    int writeDest;
    int introTicks;         // "** SRV 2000 **" when the panel opens
    unsigned blink;
    int pressedBtn;
    int pressedRock, pressedDir, rockTicks;
    bool rockFast;
    char flash[64];
    int flashTicks;
    // drag
    int dragParam;
    int dragRock;
    CGFloat dragStartY, dragStartValue, rockAcc;
    // drawer
    double drop, dropFrom, dropTo, dropStart;
    // naming
    NSTextField* nameField;
    NSTextField* retiredField;
    int namingMemory;
}
- (id) initWithFrame: (NSRect) frame host: (EditorHost*) h;
- (void) shutdown;
@end

@implementation TBSRV2000PanelView

- (id) initWithFrame: (NSRect) frame host: (EditorHost*) h
{
    self = [super initWithFrame: frame];
    if (self)
    {
        host = h;
        for (int i = 0; i < kNumParams; ++i) shown[i] = host->getParam (i);
        meterDb = -120.0f;
        disp = kDispUsual; eqFilter = 0; writeArmed = false; writeDest = kFirstUser;
        introTicks = 24; blink = 0;
        pressedBtn = -1; pressedRock = -1; pressedDir = 0; rockTicks = 0; rockFast = false;
        flash[0] = 0; flashTicks = 0;
        dragParam = -1; dragRock = -1; rockAcc = 0.0;
        drop = dropFrom = dropTo = 0.0; dropStart = 0.0;
        anim = nil; repeatTimer = nil; backdrop = nil; nameField = nil; retiredField = nil; namingMemory = -1;
        host->refreshMemories();
        timer = [[NSTimer timerWithTimeInterval: 1.0 / 20.0 target: self selector: @selector (tick:)
                                       userInfo: nil repeats: YES] retain];
        [[NSRunLoop currentRunLoop] addTimer: timer forMode: NSDefaultRunLoopMode];
        [[NSRunLoop currentRunLoop] addTimer: timer forMode: NSEventTrackingRunLoopMode];
    }
    return self;
}

- (void) stopRepeat
{
    if (repeatTimer) { [repeatTimer invalidate]; [repeatTimer release]; repeatTimer = nil; }
}

- (void) shutdown
{
    [NSObject cancelPreviousPerformRequestsWithTarget: self];
    namingMemory = -1;
    [self dropRetired];
    if (nameField)
    {
        [nameField setDelegate: nil];
        [nameField setTarget: nil];
        [nameField removeFromSuperview];
        [nameField release];
        nameField = nil;
    }
    [self stopRepeat];
    if (timer) { [timer invalidate]; [timer release]; timer = nil; }
    if (anim) { [anim invalidate]; [anim release]; anim = nil; }
    if (backdrop) { [backdrop release]; backdrop = nil; }
    host = 0;
}

- (void) dealloc
{
    [self shutdown];
    [super dealloc];
}

- (BOOL) isFlipped { return YES; }
- (BOOL) isOpaque { return YES; }
- (BOOL) acceptsFirstMouse: (NSEvent*) e { (void) e; return YES; }

- (void) tick: (NSTimer*) t
{
    (void) t;
    if (! host) return;
    bool changed = false;
    for (int i = 0; i < kNumParams; ++i)
    {
        const float v = host->getParam (i);
        if (v != shown[i]) { shown[i] = v; changed = true; }
    }
    ++blink;
    if (introTicks > 0) { --introTicks; changed = true; }
    if (flashTicks > 0 && --flashTicks == 0) { flash[0] = 0; changed = true; }
    // blinking lamps and windows
    if (writeArmed || disp != kDispUsual || isOn (shown[kInfinite])) changed = true;
    if (disp == kDispFurther && [self mode] != kModeReverb) { disp = kDispUsual; changed = true; }
    const float m = host->getMeterDb();
    const bool lamps = std::fabs (m - meterDb) > 0.2f;
    meterDb = m;
    if (changed) [self setNeedsDisplay: YES];
    else if (lamps) [self setNeedsDisplayInRect: kMeterRect];
}

//------------------------------------------------------------------------------
// State helpers

- (int) mode { return modeIndex (shown[kMode]); }
- (int) memoryNum { return memoryNumber (shown[kMemory]); }
- (bool) roomSimOn { return [self mode] == kModeReverb && isOn (shown[kRoomSim]); }

// The parameter Shift Button k (0..5) changes in the current display, or -1
- (int) rockerParam: (int) k
{
    if (k == 0) return kMemory;
    const int mode = [self mode];
    if (disp == kDispEq)
    {
        const int b = eqBase (mode);
        if (k == 1) return -2;                              // filter select (panel state)
        if (k == 2) return eqFilter == 2 ? -1 : b + eqFilter * 3;
        if (k == 3) return eqFilter == 2 ? b + 6 : b + eqFilter * 3 + 1;
        if (k == 4) return eqFilter == 2 ? b + 7 : b + eqFilter * 3 + 2;
        return -1;
    }
    if (disp == kDispFurther)
    {
        static const int f[6] = { kMemory, kRD, kAtkGain, kAtkTime, kED, kErLvl };
        return f[k];
    }
    if (mode == kModeNonLin)
    {
        static const int f[6] = { kMemory, kNlPreDly, kNlTime, kGate, -1, kNlOut };
        return f[k];
    }
    if (mode == kModeDelay)
    {
        static const int f[6] = { kMemory, kDlyFb, -1, kDlyTime, -1, kDlyOut };
        return f[k];
    }
    static const int f[6] = { kMemory, kPreDly, kRevTime, kHfDamp, kRevSel, kRevOut };
    return f[k];
}

- (void) setFlash: (const char*) s
{
    std::snprintf (flash, sizeof (flash), "%s", s);
    flashTicks = 40;
    [self setNeedsDisplay: YES];
}

// What a window shows for a parameter (Room Simulate's values while it's on)
- (void) valueText: (int) p into: (char*) out size: (int) size
{
    if ([self roomSimOn] && roomSimLocked (p) && p < kRHiQ)
    {
        const NaturalSettings n = roomSimulate (revSelIndex (shown[kRevSel]));
        double r = 0.0;
        switch (p)
        {
            case kPreDly:   r = n.preDelay; break;
            case kRevTime:  r = n.revTime; break;
            case kHfDamp:   r = n.hfDamp; break;
            case kRD:       r = n.rd; break;
            case kAtkGain:  r = n.atkGain; break;
            case kAtkTime:  r = n.atkTime; break;
            case kED:       r = n.ed; break;
            default:        r = n.erLevel; break;
        }
        formatReal (p, r, out, size);
        return;
    }
    if (p == kRevTime)
    {
        formatReal (p, clampRevTime (toReal (kRevTime, shown[kRevTime]), revSelIndex (shown[kRevSel])), out, size);
        return;
    }
    formatParam (p, shown[p], out, size);
}

// The six windows' text and legends
- (void) windows: (std::string*) text legends: (const char**) leg
{
    char b[32];
    for (int k = 0; k < 6; ++k) { text[k] = ""; leg[k] = ""; }
    if (introTicks > 0)
    {
        text[0] = "**"; text[1] = "SRV"; text[2] = "2"; text[3] = "000"; text[4] = "**";
        return;
    }
    const int mode = [self mode];
    leg[0] = "MEMORY NO";
    if (writeArmed)
    {
        // the destination flashes
        if ((blink / 4) % 2 == 0) { std::snprintf (b, sizeof (b), "%d", writeDest); text[0] = b; }
        text[1] = "WRI"; text[2] = "TE "; leg[1] = "WRITE TO";
        return;
    }
    std::snprintf (b, sizeof (b), "%d", [self memoryNum]);
    text[0] = b;
    if (disp == kDispEq)
    {
        static const char* const fn[3] = { "HI", "MID", "LO" };
        text[1] = fn[eqFilter];
        for (int k = 2; k <= 4; ++k)
        {
            const int p = [self rockerParam: k];
            if (p >= 0) { [self valueText: p into: b size: sizeof (b)]; text[k] = b; }
        }
        leg[1] = "FILTER"; leg[2] = eqFilter == 2 ? "" : "Q"; leg[3] = "FREQUENCY"; leg[4] = "BOOST/CUT";
        return;
    }
    if (disp == kDispFurther)
    {
        static const char* const fl[6] = { "MEMORY NO", "RD", "A", "AT", "ED", "LEVEL" };
        for (int k = 1; k < 6; ++k) { [self valueText: [self rockerParam: k] into: b size: sizeof (b)]; text[k] = b; leg[k] = fl[k]; }
        return;
    }
    static const char* const lr[6] = { "MEMORY NO", "PRE DELAY", "REV TIME", "HF DAMP", "REV SEL", "OUTPUT" };
    static const char* const ln[6] = { "MEMORY NO", "PRE DELAY", "REV TIME", "GATE TIME", "", "OUTPUT" };
    static const char* const ld[6] = { "MEMORY NO", "FEEDBACK", "", "DELAY TIME", "", "OUTPUT" };
    const char* const* l = mode == kModeNonLin ? ln : (mode == kModeDelay ? ld : lr);
    for (int k = 1; k < 6; ++k)
    {
        leg[k] = l[k];
        const int p = [self rockerParam: k];
        if (p < 0) continue;
        [self valueText: p into: b size: sizeof (b)];
        text[k] = b;
    }
    if (mode == kModeReverb && isOn (shown[kInfinite])) text[2] = "INF";
}

//------------------------------------------------------------------------------
// Drawing: the fixed parts, once

- (void) drawEarScrew: (NSPoint) c
{
    NSBezierPath* slot = [NSBezierPath bezierPathWithRoundedRect: NSMakeRect (c.x - 7.0, c.y - 11.0, 14.0, 22.0) xRadius: 7.0 yRadius: 7.0];
    [rgb (4, 4, 4) set];
    [slot fill];
    [rgba (255, 255, 255, 0.10) set];
    [slot setLineWidth: 1.0];
    [slot stroke];
}

// A knurled black knob with a coloured cap (the unit's knobs have orange and blue caps)
- (void) drawKnobFace: (NSPoint) c radius: (CGFloat) r value: (CGFloat) v ridges: (int) ridges cap: (NSColor*) capCol
{
    const CGFloat a = valueAngle (v);
    NSBezierPath* body = [NSBezierPath bezierPath];
    for (int k = 0; k <= ridges * 4; ++k)
    {
        const CGFloat t = (CGFloat) (2.0 * M_PI * k / (ridges * 4));
        const CGFloat rr = r * (1.0 - 0.05 * (0.5 - 0.5 * std::cos (ridges * t)));
        const NSPoint p = polar (c.x, c.y, rr, t + a);
        if (k == 0) [body moveToPoint: p]; else [body lineToPoint: p];
    }
    [body closePath];
    [NSGraphicsContext saveGraphicsState];
    NSShadow* sh = [[[NSShadow alloc] init] autorelease];
    [sh setShadowOffset: NSMakeSize (1.5, -3.0)];
    [sh setShadowBlurRadius: 5.0];
    [sh setShadowColor: [NSColor colorWithCalibratedWhite: 0.0 alpha: 0.9]];
    [sh set];
    [rgb (10, 10, 10) set];
    [body fill];
    [NSGraphicsContext restoreGraphicsState];
    NSGradient* g = [[[NSGradient alloc] initWithColorsAndLocations:
                        rgb (86, 86, 86), 0.0, rgb (38, 38, 38), 0.5, rgb (10, 10, 10), 1.0, nil] autorelease];
    [g drawInBezierPath: body relativeCenterPosition: NSMakePoint (-0.35, 0.5)];
    [[NSColor colorWithCalibratedWhite: 0.0 alpha: 0.6] set];
    for (int k = 0; k < ridges; ++k)
    {
        const CGFloat t = (CGFloat) (2.0 * M_PI * k / ridges) + a;
        const NSPoint p0 = polar (c.x, c.y, r * 0.82, t), p1 = polar (c.x, c.y, r * 0.97, t);
        line (p0.x, p0.y, p1.x, p1.y, 0.9);
    }
    const CGFloat rc = r * 0.70;
    NSBezierPath* cap = [NSBezierPath bezierPathWithOvalInRect: NSMakeRect (c.x - rc, c.y - rc, 2 * rc, 2 * rc)];
    if (capCol)
    {
        NSColor* hi = [capCol blendedColorWithFraction: 0.45 ofColor: [NSColor whiteColor]];
        NSColor* lo = [capCol blendedColorWithFraction: 0.45 ofColor: [NSColor blackColor]];
        NSGradient* cg = [[[NSGradient alloc] initWithColorsAndLocations: hi, 0.0, capCol, 0.55, lo, 1.0, nil] autorelease];
        [cg drawInBezierPath: cap relativeCenterPosition: NSMakePoint (-0.3, 0.45)];
    }
    else
    {
        NSGradient* cg = [[[NSGradient alloc] initWithColorsAndLocations:
                             rgb (64, 64, 64), 0.0, rgb (26, 26, 26), 0.6, rgb (8, 8, 8), 1.0, nil] autorelease];
        [cg drawInBezierPath: cap relativeCenterPosition: NSMakePoint (-0.3, 0.45)];
    }
    [[NSColor colorWithCalibratedWhite: 0.0 alpha: 0.7] set];
    [cap setLineWidth: 0.8];
    [cap stroke];
    [(capCol ? rgb (16, 16, 16) : rgb (236, 236, 232)) set];
    NSBezierPath* p = [NSBezierPath bezierPath];
    [p moveToPoint: polar (c.x, c.y, r * (capCol ? 0.18 : 0.30), a)];
    [p lineToPoint: polar (c.x, c.y, r * 0.92, a)];
    [p setLineWidth: r > 20.0 ? 2.8 : 2.0];
    [p setLineCapStyle: NSRoundLineCapStyle];
    [p stroke];
}

- (void) drawTicks: (NSPoint) c radius: (CGFloat) r n: (int) n
{
    [ink() set];
    for (int k = 0; k <= n; ++k)
    {
        const CGFloat a = valueAngle ((CGFloat) k / n);
        const NSPoint p0 = polar (c.x, c.y, r + 4.0, a), p1 = polar (c.x, c.y, r + (k % 2 == 0 ? 10.0 : 7.0), a);
        line (p0.x, p0.y, p1.x, p1.y, k % 2 == 0 ? 1.5 : 1.0);
    }
}

- (void) drawPlainButton: (NSRect) r pressed: (bool) pressed
{
    NSBezierPath* bez = [NSBezierPath bezierPathWithRoundedRect: NSInsetRect (r, -3.0, -3.0) xRadius: 3.0 yRadius: 3.0];
    [rgb (6, 6, 6) set];
    [bez fill];
    const NSRect cap = pressed ? NSOffsetRect (r, 0.0, 1.5) : r;
    NSBezierPath* bp = [NSBezierPath bezierPathWithRoundedRect: cap xRadius: 2.5 yRadius: 2.5];
    NSGradient* g = [[[NSGradient alloc] initWithStartingColor: pressed ? rgb (54, 54, 54) : rgb (78, 78, 78)
                                                   endingColor: pressed ? rgb (34, 34, 34) : rgb (44, 44, 44)] autorelease];
    [g drawInBezierPath: bp angle: 90.0];
    [rgba (255, 255, 255, pressed ? 0.06 : 0.16) set];
    line (NSMinX (cap) + 3.0, NSMinY (cap) + 1.0, NSMaxX (cap) - 3.0, NSMinY (cap) + 1.0, 1.0);
    [rgba (0, 0, 0, 0.8) set];
    [bp setLineWidth: 1.0];
    [bp stroke];
}

- (CGFloat) cellX: (int) win cell: (int) c
{
    int total = 0;
    for (int k = 0; k < 6; ++k) total += kWinChars[k];
    const CGFloat w = total * kCellW + 5 * kWinGap;
    CGFloat x = NSMinX (kGlassRect) + (kGlassRect.size.width - w) * 0.5;
    for (int k = 0; k < win; ++k) x += kWinChars[k] * kCellW + kWinGap;
    return x + c * kCellW;
}

- (NSImage*) backdropImage
{
    if (backdrop) return backdrop;
    const CGFloat w = (CGFloat) kEditorWidth, h = (CGFloat) kEditorHeight;
    backdrop = [[NSImage alloc] initWithSize: NSMakeSize (w, h)];
    [backdrop lockFocusFlipped: YES];

    // Black metal face, faintly grained, with the rack ears either side
    NSGradient* fg = [[[NSGradient alloc] initWithColorsAndLocations:
                         rgb (36, 36, 37), 0.0, rgb (22, 22, 23), 0.5, rgb (15, 15, 16), 1.0, nil] autorelease];
    [fg drawInRect: NSMakeRect (0, 0, w, h) angle: 90.0];
    unsigned seed = 2000u;
    for (int k = 0; k < 14000; ++k)
    {
        seed = seed * 1664525u + 1013904223u; const CGFloat x = (seed >> 8) / 16777216.0 * w;
        seed = seed * 1664525u + 1013904223u; const CGFloat y = (seed >> 8) / 16777216.0 * h;
        seed = seed * 1664525u + 1013904223u; const double q = (seed >> 8) / 16777216.0;
        [[NSColor colorWithCalibratedWhite: q < 0.5 ? 1.0 : 0.0 alpha: 0.025 + 0.04 * q] set];
        NSRectFillUsingOperation (NSMakeRect (x, y, 1.0, 1.0), NSCompositeSourceOver);
    }
    [rgb (10, 10, 10) set];
    NSRectFill (NSMakeRect (0, 0, kEarW, h));
    NSRectFill (NSMakeRect (w - kEarW, 0, kEarW, h));
    [rgba (255, 255, 255, 0.07) set];
    line (kEarW, 0, kEarW, h, 1.0);
    line (w - kEarW, 0, w - kEarW, h, 1.0);
    [self drawEarScrew: NSMakePoint (kEarW * 0.5, 40.0)];
    [self drawEarScrew: NSMakePoint (kEarW * 0.5, (CGFloat) kFaceHeight - 40.0)];
    [self drawEarScrew: NSMakePoint (w - kEarW * 0.5, 40.0)];
    [self drawEarScrew: NSMakePoint (w - kEarW * 0.5, (CGFloat) kFaceHeight - 40.0)];

    // Title: the TB logo where the maker's badge was, then the model name
    tblogo::drawTBLogo (NSMakeRect (46.0, 14.0, 112.0, 60.0), rgb (236, 236, 232));
    {
        drawTextLeft ("DIGITAL", boldFont (12.0), ink(), 182.0, 31.0, 2.0);
        drawTextLeft ("REVERB", boldFont (12.0), ink(), 182.0, 49.0, 2.0);
        NSString* s = @"SRV-2000";
        NSMutableDictionary* at = [NSMutableDictionary dictionaryWithDictionary: textAttrs (italicBold (40.0), rgb (240, 240, 236), 2.0)];
        [s drawAtPoint: NSMakePoint (266.0, 16.0) withAttributes: at];
    }
    [rgba (255, 255, 255, 0.25) set];
    line (182.0, 66.0, 470.0, 66.0, 1.0);

    // INPUT and BALANCE
    drawText ("INPUT", boldFont (10.5), ink(), kInKnob.x, 104.0, 1.0);
    drawText ("BALANCE", boldFont (10.5), ink(), kBalKnob.x, 104.0, 1.0);
    [self drawTicks: kInKnob radius: kInR n: 12];
    [self drawTicks: kBalKnob radius: kBalR n: 10];
    {
        // INPUT scale in dB: -24 .. 0 .. +12
        const double marks[4] = { -24, -12, 0, 12 };
        const char* const names[4] = { "-24", "-12", "0", "+12" };
        for (int k = 0; k < 4; ++k)
        {
            const CGFloat a = valueAngle ((CGFloat) toNorm (kInput, marks[k]));
            const NSPoint p = polar (kInKnob.x, kInKnob.y, kInR + 20.0, a);
            drawText (names[k], boldFont (8.5), ink(), p.x, p.y);
        }
        drawText ("dB", boldFont (8.0), dimInk(), kInKnob.x, kInKnob.y + kInR + 22.0);
        const NSPoint d = polar (kBalKnob.x, kBalKnob.y, kBalR + 18.0, valueAngle (0.0));
        const NSPoint r = polar (kBalKnob.x, kBalKnob.y, kBalR + 18.0, valueAngle (1.0));
        drawText ("DIR", boldFont (8.5), ink(), d.x - 2.0, d.y + 6.0);
        drawText ("REV", boldFont (8.5), ink(), r.x + 2.0, r.y + 6.0);
    }

    // Level meter window
    {
        NSBezierPath* mw = [NSBezierPath bezierPathWithRect: kMeterRect];
        [rgb (6, 6, 6) set];
        [mw fill];
        [rgba (255, 255, 255, 0.10) set];
        [mw setLineWidth: 1.0];
        [mw stroke];
        drawText ("LEVEL", boldFont (8.5), ink(), NSMidX (kMeterRect), NSMinY (kMeterRect) + 11.0, 0.8);
        for (int k = 0; k < 7; ++k)
            drawTextLeft (kMeterNames[k], boldFont (8.5), ink(), NSMidX (kMeterRect) + 4.0, NSMinY (kMeterRect) + 30.0 + k * 15.5);
        drawText ("dB", boldFont (7.5), dimInk(), NSMidX (kMeterRect), NSMaxY (kMeterRect) - 7.0);
    }

    // Display window (smoked glass) with the mode lamp legends and the VFD glass
    {
        NSBezierPath* dw = [NSBezierPath bezierPathWithRect: kWindowRect];
        NSGradient* gg = [[[NSGradient alloc] initWithStartingColor: rgb (12, 14, 14) endingColor: rgb (4, 5, 6)] autorelease];
        [gg drawInBezierPath: dw angle: 90.0];
        [rgba (255, 255, 255, 0.12) set];
        [dw setLineWidth: 1.0];
        [dw stroke];
        static const char* const lampNames[5] = { "REVERB", "NON LNR", "DELAY", "EQ", "FURTHER" };
        for (int k = 0; k < 5; ++k)
            drawTextLeft (lampNames[k], boldFont (9.0), dimInk(), kLampX + 12.0, kLampY0 + k * kLampDy, 0.6);
        NSBezierPath* gl = [NSBezierPath bezierPathWithRect: kGlassRect];
        NSGradient* vg = [[[NSGradient alloc] initWithStartingColor: rgb (8, 18, 20) endingColor: rgb (3, 8, 10)] autorelease];
        [vg drawInBezierPath: gl angle: 90.0];
        [rgba (96, 255, 214, 0.10) set];
        [gl setLineWidth: 1.0];
        [gl stroke];
        // fine mesh, as a fluorescent display's grid
        [rgba (96, 255, 214, 0.035) set];
        for (CGFloat x = NSMinX (kGlassRect) + 3.0; x < NSMaxX (kGlassRect); x += 3.0) line (x, NSMinY (kGlassRect) + 1, x, NSMaxY (kGlassRect) - 1, 0.5);
        for (int k = 0; k < 6; ++k)
        {
            char n[4]; std::snprintf (n, sizeof (n), "%d", k + 1);
            const CGFloat cx = [self cellX: k cell: 0] + kWinChars[k] * kCellW * 0.5;
            drawText (n, boldFont (8.0), rgb (34, 90, 80), cx, kWinNumY);
        }
    }

    // Button groups (dashed) and labels
    {
        [rgba (214, 214, 210, 0.30) set];
        CGFloat dash[2] = { 3.0, 3.0 };
        NSBezierPath* g1 = [NSBezierPath bezierPathWithRect: NSMakeRect (42.0, 252.0, 356.0, 120.0)];
        [g1 setLineDash: dash count: 2 phase: 0.0];
        [g1 setLineWidth: 1.0];
        [g1 stroke];
        NSBezierPath* g2 = [NSBezierPath bezierPathWithRect: NSMakeRect (418.0, 252.0, 532.0, 136.0)];
        [g2 setLineDash: dash count: 2 phase: 0.0];
        [g2 setLineWidth: 1.0];
        [g2 stroke];
        for (int k = 0; k < 6; ++k)
        {
            const CGFloat cx = kRockX0 + k * kRockDx;
            char n[4]; std::snprintf (n, sizeof (n), "%d", k + 1);
            drawText (n, boldFont (10.0), ink(), cx, 265.0);
            drawText (kRockNames[k], boldFont (8.0), ink(), cx, kRockY + kRockH + 14.0, 0.5);
        }
        drawText ("SHIFT", boldFont (8.0), dimInk(), 436.0, 265.0, 0.6);
        drawText ("POWER", boldFont (10.0), ink(), NSMidX (kPowerRect), NSMaxY (kPowerRect) + 14.0, 1.0);
    }

    // Strip rule
    [rgba (255, 255, 255, 0.14) set];
    line (kEarW, (CGFloat) kFaceHeight + 0.5, w - kEarW, (CGFloat) kFaceHeight + 0.5, 1.0);
    [rgba (0, 0, 0, 0.6) set];
    line (kEarW, (CGFloat) kFaceHeight + 1.5, w - kEarW, (CGFloat) kFaceHeight + 1.5, 1.0);

    [backdrop unlockFocus];
    return backdrop;
}

//------------------------------------------------------------------------------
// Drawing: the live parts

- (void) drawLamp: (NSPoint) c on: (bool) on color: (NSColor*) col
{
    NSBezierPath* p = [NSBezierPath bezierPathWithOvalInRect: NSMakeRect (c.x - 3.5, c.y - 3.5, 7.0, 7.0)];
    if (on) glowFill (p, col, 8.0);
    else { [[col blendedColorWithFraction: 0.85 ofColor: [NSColor blackColor]] set]; [p fill]; }
    [rgba (0, 0, 0, 0.8) set];
    [p setLineWidth: 0.6];
    [p stroke];
}

- (void) drawMeter
{
    for (int k = 0; k < 7; ++k)
    {
        const bool on = meterDb >= kMeterDb[k];
        const NSRect r = NSMakeRect (NSMinX (kMeterRect) + 14.0, NSMinY (kMeterRect) + 27.0 + k * 15.5, 18.0, 7.0);
        NSBezierPath* p = [NSBezierPath bezierPathWithRoundedRect: r xRadius: 1.5 yRadius: 1.5];
        NSColor* c = k == 0 ? rgb (255, 50, 40) : (k == 1 ? rgb (255, 214, 40) : rgb (80, 240, 100));
        if (on) glowFill (p, c, 6.0);
        else { [[c blendedColorWithFraction: 0.82 ofColor: [NSColor blackColor]] set]; [p fill]; }
    }
}

// One 14-segment character of the fluorescent display
- (void) drawSegChar: (char) ch dot: (bool) dot at: (NSRect) r dim: (bool) dimmed
{
    const unsigned m = segPattern (ch);
    const CGFloat x = NSMinX (r), y = NSMinY (r), w = r.size.width, h = r.size.height;
    const CGFloat t = 3.2, sl = 3.0, in = 2.2;
    struct S { CGFloat x0, y0, x1, y1; } s[14] = {
        { in, 0, w - in, 0 },                         // a
        { w, in, w, h * 0.5 - in },                   // b
        { w, h * 0.5 + in, w, h - in },               // c
        { in, h, w - in, h },                         // d
        { 0, h * 0.5 + in, 0, h - in },               // e
        { 0, in, 0, h * 0.5 - in },                   // f
        { in, h * 0.5, w * 0.5 - in * 0.6, h * 0.5 }, // g1
        { w * 0.5 + in * 0.6, h * 0.5, w - in, h * 0.5 },  // g2
        { in * 1.6, in * 1.6, w * 0.5 - in, h * 0.5 - in },     // h
        { w * 0.5, in, w * 0.5, h * 0.5 - in },                 // i
        { w - in * 1.6, in * 1.6, w * 0.5 + in, h * 0.5 - in }, // j
        { in * 1.6, h - in * 1.6, w * 0.5 - in, h * 0.5 + in }, // k
        { w * 0.5, h * 0.5 + in, w * 0.5, h - in },             // l
        { w - in * 1.6, h - in * 1.6, w * 0.5 + in, h * 0.5 + in } // m
    };
    NSColor* onC = dimmed ? vfdDim() : vfdOn();
    for (int k = 0; k < 14; ++k)
    {
        NSBezierPath* p = [NSBezierPath bezierPath];
        [p moveToPoint: NSMakePoint (x + s[k].x0 + sl * (1.0 - s[k].y0 / h), y + s[k].y0)];
        [p lineToPoint: NSMakePoint (x + s[k].x1 + sl * (1.0 - s[k].y1 / h), y + s[k].y1)];
        [p setLineWidth: t];
        [p setLineCapStyle: NSRoundLineCapStyle];
        if (m & (1u << k)) glowStroke (p, onC, 6.0);
        else { [vfdOff() set]; [p stroke]; }
    }
    NSBezierPath* d = [NSBezierPath bezierPathWithOvalInRect: NSMakeRect (x + w + 2.5, y + h - 2.5, 4.5, 4.5)];
    if (dot) glowFill (d, onC, 5.0); else { [vfdOff() set]; [d fill]; }
}

- (void) drawDisplay
{
    // Mode lamps: REVERB (flashing while INFINITE), NON LNR, DELAY; EQ and FURTHER flash in their displays
    const int mode = [self mode];
    const bool fl = (blink / 5) % 2 == 0;
    const bool lit[5] = {
        mode == kModeReverb && (! isOn (shown[kInfinite]) || fl),
        mode == kModeNonLin,
        mode == kModeDelay,
        disp == kDispEq && fl,
        disp == kDispFurther && fl
    };
    for (int k = 0; k < 5; ++k) [self drawLamp: NSMakePoint (kLampX + 3.0, kLampY0 + k * kLampDy) on: lit[k] color: lampGreen()];

    std::string text[6];
    const char* leg[6];
    [self windows: text legends: leg];
    for (int w = 0; w < 6; ++w)
    {
        Cells c = toCells (text[w].c_str(), kWinChars[w]);
        // the edited dot: lower right of display 1 (User Manual p.25)
        if (w == 0 && introTicks == 0 && ! writeArmed && host && host->memoryEdited()) c.dot[kWinChars[0] - 1] = true;
        for (int k = 0; k < kWinChars[w]; ++k)
            [self drawSegChar: c.ch[k] dot: c.dot[k] at: NSMakeRect ([self cellX: w cell: k] + 4.0, kCellY, kCellW - 10.0, kCellH) dim: false];
        if (leg[w][0])
            drawText (leg[w], boldFont (7.5), rgb (80, 220, 188), [self cellX: w cell: 0] + kWinChars[w] * kCellW * 0.5, kLegendY, 0.3);
    }
    if (writeArmed)
        drawText ("SHIFT 1 CHOOSES 33-99  \xc2\xb7  WRITE AGAIN STORES", boldFont (8.0), rgb (80, 220, 188), NSMidX (kGlassRect), kLegendY + 26.0, 0.4);
    else if ([self roomSimOn])
        drawText ("ROOM SIMULATE", boldFont (8.0), rgb (80, 220, 188), NSMidX (kGlassRect), kLegendY + 26.0, 1.0);
}

- (void) drawButtons
{
    for (int b = 0; b < kNumBtns; ++b)
    {
        const NSRect r = kBtnRects[b];
        if (b == kBtnMono || b == kBtnStereo)
        {
            // a two-way switch, lit on the engaged side
            const bool on = (b == kBtnStereo) == isOn (shown[kStereo]);
            [self drawPlainButton: r pressed: on];
            if (on)
            {
                NSBezierPath* glow = [NSBezierPath bezierPathWithRoundedRect: NSInsetRect (NSOffsetRect (r, 0.0, 1.5), 3.0, 3.0) xRadius: 2.0 yRadius: 2.0];
                glowFill (glow, rgba (96, 255, 214, 0.22), 8.0);
            }
            drawText (kBtnLine1[b], boldFont (11.0), on ? vfdOn() : dimInk(), NSMidX (r), NSMidY (r) + (on ? 1.5 : 0.0), 1.0);
            continue;
        }
        [self drawPlainButton: r pressed: pressedBtn == b];
        const CGFloat dy = pressedBtn == b ? 1.5 : 0.0;
        if (kBtnLine2[b][0])
        {
            drawText (kBtnLine1[b], boldFont (9.5), ink(), NSMidX (r), NSMidY (r) - 7.0 + dy, 0.6);
            drawText (kBtnLine2[b], boldFont (9.5), ink(), NSMidX (r), NSMidY (r) + 7.0 + dy, 0.6);
        }
        else
            drawText (kBtnLine1[b], boldFont (11.0), ink(), NSMidX (r), NSMidY (r) + dy, 1.0);
        if (kBtnHasLamp[b])
        {
            bool on = false;
            NSColor* c = lampRed();
            if (b == kBtnRoomSim)  on = [self roomSimOn];
            if (b == kBtnWrite)    on = writeArmed && (blink / 4) % 2 == 0;
            if (b == kBtnInfinite) on = isOn (shown[kInfinite]);
            if (b == kBtnBypass)   { on = isOn (shown[kBypass]); c = rgb (255, 200, 40); }
            if (b == kBtnAddOn)    on = isOn (shown[kAddOn]);
            [self drawLamp: NSMakePoint (NSMidX (r), NSMinY (r) - 8.0) on: on color: c];
        }
    }
    // POWER: always on in the plugin
    [self drawPlainButton: kPowerRect pressed: true];
    [self drawLamp: NSMakePoint (NSMidX (kPowerRect), NSMidY (kPowerRect) + 1.5) on: true color: lampRed()];
}

- (NSRect) rockRect: (int) k
{
    return NSMakeRect (kRockX0 + k * kRockDx - kRockW * 0.5, kRockY, kRockW, kRockH);
}

- (void) drawRockers
{
    for (int k = 0; k < 6; ++k)
    {
        const NSRect r = [self rockRect: k];
        NSBezierPath* bez = [NSBezierPath bezierPathWithRoundedRect: NSInsetRect (r, -3.0, -3.0) xRadius: 4.0 yRadius: 4.0];
        [rgb (4, 4, 4) set];
        [bez fill];
        const int dir = pressedRock == k ? pressedDir : 0;
        const bool active = [self rockerParam: k] != -1;
        // the rocker: two halves meeting at the pivot; the pressed half sinks
        for (int half = 0; half < 2; ++half)
        {
            NSRect hr = NSMakeRect (NSMinX (r), NSMinY (r) + half * kRockH * 0.5, kRockW, kRockH * 0.5);
            const bool down = (half == 0 && dir > 0) || (half == 1 && dir < 0);
            NSBezierPath* hp = [NSBezierPath bezierPathWithRoundedRect: NSInsetRect (hr, 1.0, 1.0) xRadius: 3.0 yRadius: 3.0];
            NSColor* top = down ? rgb (40, 40, 40) : rgb (86, 86, 86);
            NSColor* bot = down ? rgb (26, 26, 26) : rgb (40, 40, 40);
            NSGradient* g = [[[NSGradient alloc] initWithStartingColor: half == 0 ? top : bot endingColor: half == 0 ? bot : top] autorelease];
            [g drawInBezierPath: hp angle: 90.0];
            [rgba (0, 0, 0, 0.85) set];
            [hp setLineWidth: 1.0];
            [hp stroke];
            NSBezierPath* tri = [NSBezierPath bezierPath];
            const CGFloat cx = NSMidX (hr), cy = NSMidY (hr) + (half == 0 ? -3.0 : 3.0);
            if (half == 0) { [tri moveToPoint: NSMakePoint (cx, cy - 6)]; [tri lineToPoint: NSMakePoint (cx + 7, cy + 5)]; [tri lineToPoint: NSMakePoint (cx - 7, cy + 5)]; }
            else           { [tri moveToPoint: NSMakePoint (cx, cy + 6)]; [tri lineToPoint: NSMakePoint (cx + 7, cy - 5)]; [tri lineToPoint: NSMakePoint (cx - 7, cy - 5)]; }
            [tri closePath];
            [(active ? ink() : rgb (70, 70, 70)) set];
            [tri fill];
        }
        [rgb (0, 0, 0) set];
        line (NSMinX (r) + 2.0, NSMidY (r), NSMaxX (r) - 2.0, NSMidY (r), 2.0);
    }
}

- (void) drawStrip
{
    [self drawPlainButton: kDrawerBtn pressed: dropTo > 0.5];
    char cap[96];
    std::snprintf (cap, sizeof (cap), "%s PARAMETERS", dropTo > 0.5 ? "\xe2\x96\xb2" : "\xe2\x96\xbc");
    drawText (cap, boldFont (12.0), ink(), NSMidX (kDrawerBtn), NSMidY (kDrawerBtn), 1.0);

    // Readout: the memory's name, or a message
    NSBezierPath* rb = [NSBezierPath bezierPathWithRect: kReadout];
    NSGradient* vg = [[[NSGradient alloc] initWithStartingColor: rgb (8, 18, 20) endingColor: rgb (3, 8, 10)] autorelease];
    [vg drawInBezierPath: rb angle: 90.0];
    [rgba (96, 255, 214, 0.18) set];
    [rb setLineWidth: 1.0];
    [rb stroke];
    if (nameField) return;
    char text[128];
    if (flash[0]) std::snprintf (text, sizeof (text), "%s", flash);
    else
    {
        char nm[64] = { 0 };
        const int n = [self memoryNum];
        host->memoryName (n, nm, sizeof (nm));
        std::snprintf (text, sizeof (text), "%02d  %s%s", n, nm, host->memoryEdited() ? "  *" : "");
    }
    NSDictionary* at = textAttrs (monoFont (20.0), vfdOn(), 0.5);
    NSString* s = [NSString stringWithUTF8String: text];
    if (s)
    {
        NSMutableDictionary* g = [NSMutableDictionary dictionaryWithDictionary: at];
        NSShadow* sh = [[[NSShadow alloc] init] autorelease];
        [sh setShadowOffset: NSMakeSize (0.0, 0.0)];
        [sh setShadowBlurRadius: 6.0];
        [sh setShadowColor: vfdOn()];
        [g setObject: sh forKey: NSShadowAttributeName];
        const NSSize sz = [s sizeWithAttributes: g];
        [s drawAtPoint: NSMakePoint (NSMinX (kReadout) + 16.0, NSMidY (kReadout) - sz.height * 0.5) withAttributes: g];
    }
    const int n = [self memoryNum];
    drawTextLeft (n <= kNumFactory ? "FACTORY" : "USER", boldFont (8.5), rgb (80, 220, 188), NSMaxX (kReadout) - 62.0, NSMidY (kReadout), 1.0);
}

// Drawer geometry
- (CGFloat) drawerOffset { return (CGFloat) (-(1.0 - drop) * ((CGFloat) kFaceHeight + 8.0)); }

- (NSPoint) itemCentre: (int) k
{
    const DrawerItem& it = kDrawerItems[k];
    return NSMakePoint (kEarW + kDrawerX0 + it.col * kDrawerCell, kDrawerRow0 + it.row * kDrawerDy + [self drawerOffset]);
}

- (bool) locked: (int) p { return [self roomSimOn] && roomSimLocked (p); }

- (void) drawSmallKnob: (int) p at: (NSPoint) c
{
    char val[32];
    [self valueText: p into: val size: sizeof (val)];
    const bool lk = [self locked: p];
    drawText (kInfo[p].label, boldFont (8.5), lk ? dimInk() : ink(), c.x, c.y - kSmallR - 12.0, 0.3);
    [ink() set];
    for (int k = 0; k <= 10; ++k)
    {
        const CGFloat a = valueAngle (k / 10.0);
        const NSPoint p0 = polar (c.x, c.y, kSmallR + 3.0, a), p1 = polar (c.x, c.y, kSmallR + 6.0, a);
        line (p0.x, p0.y, p1.x, p1.y, 0.9);
    }
    [self drawKnobFace: c radius: kSmallR value: shown[p] ridges: 18 cap: nil];
    drawText (val, monoFont (10.5), lk ? vfdDim() : vfdOn(), c.x, c.y + kSmallR + 12.0);
}

- (void) drawDrawer
{
    if (drop <= 0.001) return;
    const CGFloat off = [self drawerOffset];
    const NSRect r = NSOffsetRect (kDrawerRect, 0.0, off);
    [NSGraphicsContext saveGraphicsState];
    NSShadow* sh = [[[NSShadow alloc] init] autorelease];
    [sh setShadowOffset: NSMakeSize (0.0, -6.0)];
    [sh setShadowBlurRadius: 10.0];
    [sh setShadowColor: [NSColor colorWithCalibratedWhite: 0.0 alpha: 0.9]];
    [sh set];
    [rgb (28, 29, 30) set];
    NSRectFill (r);
    [NSGraphicsContext restoreGraphicsState];
    NSGradient* g = [[[NSGradient alloc] initWithStartingColor: rgb (44, 45, 46) endingColor: rgb (24, 25, 26)] autorelease];
    [g drawInRect: r angle: 90.0];
    [rgba (255, 255, 255, 0.12) set];
    NSFrameRectWithWidth (r, 1.0);
    for (int k = 0; k < kNumDrawerTitles; ++k)
    {
        const DrawerTitle& t = kDrawerTitles[k];
        const CGFloat x = kEarW + kDrawerX0 + t.col * kDrawerCell - kDrawerCell * 0.5 + 4.0;
        const CGFloat y = kDrawerRow0 + t.row * kDrawerDy - 47.0 + off;
        drawTextLeft (t.text, boldFont (10.0), rgb (80, 220, 188), x, y, 1.2);
    }
    for (int k = 0; k < kNumDrawerItems; ++k) [self drawSmallKnob: kDrawerItems[k].param at: [self itemCentre: k]];
}

- (void) drawRect: (NSRect) dirty
{
    (void) dirty;
    if (! host) return;
    [[self backdropImage] drawInRect: [self bounds] fromRect: NSZeroRect operation: NSCompositeCopy fraction: 1.0
                       respectFlipped: YES hints: nil];
    [self drawKnobFace: kInKnob radius: kInR value: shown[kInput] ridges: 36 cap: rgb (236, 112, 28)];
    [self drawKnobFace: kBalKnob radius: kBalR value: shown[kBalance] ridges: 30 cap: rgb (40, 96, 200)];
    [self drawMeter];
    [self drawDisplay];
    [self drawButtons];
    [self drawRockers];
    [self drawDrawer];
    [self drawStrip];
}

//------------------------------------------------------------------------------
// Drawer animation

- (void) toggleDrawer
{
    dropFrom = drop;
    dropTo = dropTo > 0.5 ? 0.0 : 1.0;
    dropStart = [NSDate timeIntervalSinceReferenceDate];
    if (! anim)
    {
        anim = [[NSTimer timerWithTimeInterval: 1.0 / 60.0 target: self selector: @selector (animate:)
                                      userInfo: nil repeats: YES] retain];
        [[NSRunLoop currentRunLoop] addTimer: anim forMode: NSDefaultRunLoopMode];
        [[NSRunLoop currentRunLoop] addTimer: anim forMode: NSEventTrackingRunLoopMode];
    }
    [self setNeedsDisplay: YES];
}

- (void) animate: (NSTimer*) t
{
    (void) t;
    double u = ([NSDate timeIntervalSinceReferenceDate] - dropStart) / (kDropSeconds * std::fabs (dropTo - dropFrom) + 1.0e-6);
    if (u >= 1.0) u = 1.0;
    const double e = u * u * (3.0 - 2.0 * u);
    drop = dropFrom + (dropTo - dropFrom) * e;
    if (u >= 1.0)
    {
        drop = dropTo;
        if (anim) { [anim invalidate]; [anim release]; anim = nil; }
    }
    [self setNeedsDisplay: YES];
}

// For tests: open or close the drawer at once, end the intro
- (void) setDrawerOpen: (BOOL) open
{
    if (anim) { [anim invalidate]; [anim release]; anim = nil; }
    drop = dropTo = dropFrom = open ? 1.0 : 0.0;
    [self setNeedsDisplay: YES];
}
- (void) skipIntro { introTicks = 0; [self setNeedsDisplay: YES]; }

//------------------------------------------------------------------------------
// Parameters

- (void) setParam: (int) p value: (float) v
{
    if (! host) return;
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    if (kInfo[p].taper == tChoice) v = (float) toNorm (p, toReal (p, v));
    host->guiSetParam (p, v);
    for (int i = 0; i < kNumParams; ++i) shown[i] = host->getParam (i);
    [self setNeedsDisplay: YES];
}

- (void) stepParam: (int) p dir: (int) dir
{
    if (! host) return;
    if ([self locked: p]) { [self setFlash: "ROOM SIMULATE IS ON"]; return; }
    float v = host->getParam (p);
    if (p == kRevTime)
    {
        // step from the value in use, within the selection's limits
        const int sel = revSelIndex (shown[kRevSel]);
        double lo, hi;
        revTimeLimits (sel, lo, hi);
        v = (float) toNorm (kRevTime, clampRevTime (toReal (kRevTime, v), sel));
        v = stepParam (p, v, dir);
        v = (float) toNorm (kRevTime, clampRevTime (toReal (kRevTime, v), sel));
    }
    else
        v = stepParam (p, v, dir);
    host->guiBeginEdit (p);
    [self setParam: p value: v];
    host->guiEndEdit (p);
}

// One step of Shift Button k
- (void) rockStep: (int) k dir: (int) dir
{
    if (! host || dir == 0) return;
    flash[0] = 0;
    if (k == 0)
    {
        if (writeArmed)
        {
            writeDest += dir;
            if (writeDest < kFirstUser) writeDest = kNumMemories;
            if (writeDest > kNumMemories) writeDest = kFirstUser;
        }
        else
        {
            int n = [self memoryNum] + dir;
            if (n < 1) n = kNumMemories;
            if (n > kNumMemories) n = 1;
            host->loadMemory (n);
            for (int i = 0; i < kNumParams; ++i) shown[i] = host->getParam (i);
        }
        [self setNeedsDisplay: YES];
        return;
    }
    if (writeArmed) return;
    const int p = [self rockerParam: k];
    if (p == -2)
    {
        eqFilter += dir;
        if (eqFilter < 0) eqFilter = 0;
        if (eqFilter > 2) eqFilter = 2;
    }
    else if (p >= 0)
        [self stepParam: p dir: dir];
    [self setNeedsDisplay: YES];
}

- (void) rockRepeat: (NSTimer*) t
{
    (void) t;
    if (pressedRock < 0) { [self stopRepeat]; return; }
    ++rockTicks;
    // hold: after 0.4 s, 10 steps a second at the edge, 40 near the middle
    if (rockTicks < 16) return;
    if (rockFast || (rockTicks % 4) == 0) [self rockStep: pressedRock dir: pressedDir];
}

- (void) pressButton: (int) b
{
    if (! host) return;
    flash[0] = 0;
    const int mode = [self mode];
    if (b != kBtnWrite && b != kBtnBypass && b != kBtnMono && b != kBtnStereo) writeArmed = false;
    switch (b)
    {
        case kBtnMode:
        {
            const int m = (mode + 1) % kNumModes;
            host->guiBeginEdit (kMode);
            [self setParam: kMode value: (float) toNorm (kMode, m)];
            host->guiEndEdit (kMode);
            if (disp == kDispFurther) disp = kDispUsual;
            break;
        }
        case kBtnEq:
            disp = disp == kDispEq ? kDispUsual : kDispEq;
            break;
        case kBtnFurther:
            if (mode != kModeReverb) { [self setFlash: "FURTHER LEVEL: REVERB MODE ONLY"]; break; }
            disp = disp == kDispFurther ? kDispUsual : kDispFurther;
            break;
        case kBtnRoomSim:
            if (mode != kModeReverb) { [self setFlash: "ROOM SIMULATE: REVERB MODE ONLY"]; break; }
            host->guiBeginEdit (kRoomSim);
            [self setParam: kRoomSim value: isOn (shown[kRoomSim]) ? 0.0f : 1.0f];
            host->guiEndEdit (kRoomSim);
            break;
        case kBtnWrite:
            if (writeArmed)
            {
                const int dest = writeDest;
                const bool ok = host->writeMemory (dest);
                host->refreshMemories();
                for (int i = 0; i < kNumParams; ++i) shown[i] = host->getParam (i);
                writeArmed = false;
                if (ok) [self startNaming: dest];
                else    [self setFlash: "WRITE FAILED"];
            }
            else
            {
                const int n = [self memoryNum];
                writeDest = MemoryStore::isUser (n) ? n : kFirstUser;
                writeArmed = true;
            }
            break;
        case kBtnInfinite:
            if (mode != kModeReverb) { [self setFlash: "INFINITE: REVERB MODE ONLY"]; break; }
            host->guiBeginEdit (kInfinite);
            [self setParam: kInfinite value: isOn (shown[kInfinite]) ? 0.0f : 1.0f];
            host->guiEndEdit (kInfinite);
            break;
        case kBtnAddOn:
            host->guiBeginEdit (kAddOn);
            [self setParam: kAddOn value: isOn (shown[kAddOn]) ? 0.0f : 1.0f];
            host->guiEndEdit (kAddOn);
            break;
        case kBtnMono: case kBtnStereo:
            host->guiBeginEdit (kStereo);
            [self setParam: kStereo value: b == kBtnStereo ? 1.0f : 0.0f];
            host->guiEndEdit (kStereo);
            break;
        case kBtnBypass:
            host->guiBeginEdit (kBypass);
            [self setParam: kBypass value: isOn (shown[kBypass]) ? 0.0f : 1.0f];
            host->guiEndEdit (kBypass);
            break;
        default: break;
    }
    [self setNeedsDisplay: YES];
}

//------------------------------------------------------------------------------
// Naming a user memory, over the readout: after a write, or a click on the readout
// while a user memory is in use. Return keeps the name, Esc the old one.

- (void) dropRetired
{
    if (! retiredField) return;
    [retiredField setDelegate: nil];
    [retiredField setTarget: nil];
    [retiredField removeFromSuperview];
    [retiredField release];
    retiredField = nil;
    if (! nameField && [self window]) [[self window] makeFirstResponder: self];
    [self setNeedsDisplay: YES];
}

- (void) startNaming: (int) number
{
    if (! host || ! MemoryStore::isUser (number)) return;
    if (nameField) [self finishNaming: YES];
    namingMemory = number;
    char name[64] = { 0 };
    host->memoryName (number, name, (int) sizeof (name));
    nameField = [[NSTextField alloc] initWithFrame: NSInsetRect (kReadout, 8.0, 10.0)];
    [nameField setBezeled: NO];
    [nameField setBordered: NO];
    [nameField setDrawsBackground: YES];
    [nameField setBackgroundColor: rgb (10, 30, 30)];
    [nameField setTextColor: vfdOn()];
    [nameField setFont: monoFont (22.0)];
    [nameField setAlignment: NSLeftTextAlignment];
    [nameField setFocusRingType: NSFocusRingTypeNone];
    NSString* ns = [NSString stringWithUTF8String: name];
    [nameField setStringValue: ns ? ns : @""];
    char hint[64];
    std::snprintf (hint, sizeof (hint), "NAME MEMORY %02d, RETURN", number);
    [[nameField cell] setPlaceholderString: [NSString stringWithUTF8String: hint]];
    [[nameField cell] setScrollable: YES];
    [nameField setTarget: self];
    [nameField setAction: @selector (nameEntered:)];
    [nameField setDelegate: self];
    [self addSubview: nameField];
    [[self window] makeFirstResponder: nameField];
    [self setNeedsDisplay: YES];
}

- (void) finishNaming: (BOOL) keep
{
    const int number = namingMemory;
    if (number < 0) return;
    namingMemory = -1;
    bool ok = true;
    if (keep && host && nameField)
    {
        const char* utf8 = [[nameField stringValue] UTF8String];
        ok = host->renameMemory (number, utf8 ? utf8 : "");
    }
    char msg[48];
    if (ok) std::snprintf (msg, sizeof (msg), "MEMORY %02d STORED", number);
    else    std::snprintf (msg, sizeof (msg), "WRITE MEMORY %02d FIRST, THEN NAME IT", number);
    [self setFlash: msg];
    [self dropRetired];
    retiredField = nameField;
    nameField = nil;
    [retiredField setDelegate: nil];
    [retiredField setTarget: nil];
    [self performSelector: @selector (dropRetired) withObject: nil afterDelay: 0.0];
}

- (void) nameEntered: (id) sender { (void) sender; [self finishNaming: YES]; }
- (void) controlTextDidEndEditing: (NSNotification*) n { (void) n; [self finishNaming: YES]; }
- (void) controlTextDidChange: (NSNotification*) n
{
    (void) n;
    if (! nameField) return;
    NSString* s = [nameField stringValue];
    if ([s length] > (NSUInteger) kMaxMemoryName) [nameField setStringValue: [s substringToIndex: (NSUInteger) kMaxMemoryName]];
}
- (BOOL) control: (NSControl*) c textView: (NSTextView*) tv doCommandBySelector: (SEL) sel
{
    (void) c; (void) tv;
    if (sel == @selector (cancelOperation:)) { [self finishNaming: NO]; return YES; }
    return NO;
}

//------------------------------------------------------------------------------
// Mouse

- (int) drawerParamAt: (NSPoint) p
{
    if (drop < 0.999) return -1;
    for (int k = 0; k < kNumDrawerItems; ++k)
    {
        const NSPoint c = [self itemCentre: k];
        if ((p.x - c.x) * (p.x - c.x) + (p.y - c.y) * (p.y - c.y) < (kSmallR + 9.0) * (kSmallR + 9.0)) return kDrawerItems[k].param;
    }
    return -1;
}

- (int) knobAt: (NSPoint) p
{
    const CGFloat d1 = std::sqrt ((p.x - kInKnob.x) * (p.x - kInKnob.x) + (p.y - kInKnob.y) * (p.y - kInKnob.y));
    if (d1 < kInR + 8.0) return kInput;
    const CGFloat d2 = std::sqrt ((p.x - kBalKnob.x) * (p.x - kBalKnob.x) + (p.y - kBalKnob.y) * (p.y - kBalKnob.y));
    if (d2 < kBalR + 8.0) return kBalance;
    return -1;
}

- (int) rockAt: (NSPoint) p
{
    for (int k = 0; k < 6; ++k) if (NSPointInRect (p, NSInsetRect ([self rockRect: k], -4.0, -2.0))) return k;
    return -1;
}

- (void) mouseDown: (NSEvent*) e
{
    const NSPoint p = [self convertPoint: [e locationInWindow] fromView: nil];
    if (! host) return;
    if (nameField) [self finishNaming: YES];
    for (int i = 0; i < kNumParams; ++i) shown[i] = host->getParam (i);
    introTicks = 0;

    if (NSPointInRect (p, kDrawerBtn)) { [self toggleDrawer]; return; }
    for (int b = kBtnAddOn; b <= kBtnStereo; ++b)
        if (NSPointInRect (p, kBtnRects[b])) { pressedBtn = b; [self pressButton: b]; return; }
    if (NSPointInRect (p, kReadout))
    {
        const int n = [self memoryNum];
        if (MemoryStore::isUser (n)) { host->refreshMemories(); [self startNaming: n]; }
        else [self setFlash: "FACTORY MEMORY: WRITE TO 33-99 TO NAME"];
        return;
    }

    if (drop > 0.001)
    {
        const CGFloat off = [self drawerOffset];
        if (! NSPointInRect (p, NSOffsetRect (kDrawerRect, 0.0, off))) return;
        const int dp = [self drawerParamAt: p];
        if (dp < 0) return;
        if ([self locked: dp]) { [self setFlash: "ROOM SIMULATE IS ON"]; return; }
        shown[dp] = host->getParam (dp);
        host->guiBeginEdit (dp);
        if ([e clickCount] == 2) [self setParam: dp value: defaultNorm (dp)];
        dragParam = dp;
        dragStartY = p.y;
        dragStartValue = shown[dp];
        return;
    }

    for (int b = 0; b < kNumBtns; ++b)
        if (NSPointInRect (p, NSInsetRect (kBtnRects[b], -2.0, -2.0)))
        {
            pressedBtn = b;
            [self pressButton: b];
            return;
        }

    const int rk = [self rockAt: p];
    if (rk >= 0)
    {
        const NSRect r = [self rockRect: rk];
        pressedRock = rk;
        pressedDir = p.y < NSMidY (r) ? 1 : -1;
        // near the pivot: the fast speed
        rockFast = std::fabs (p.y - NSMidY (r)) < kRockH * 0.16 || ([e modifierFlags] & NSShiftKeyMask) != 0;
        rockTicks = 0;
        dragRock = rk;
        dragStartY = p.y;
        rockAcc = 0.0;
        [self rockStep: rk dir: pressedDir];
        [self stopRepeat];
        repeatTimer = [[NSTimer timerWithTimeInterval: 1.0 / 40.0 target: self selector: @selector (rockRepeat:)
                                             userInfo: nil repeats: YES] retain];
        [[NSRunLoop currentRunLoop] addTimer: repeatTimer forMode: NSDefaultRunLoopMode];
        [[NSRunLoop currentRunLoop] addTimer: repeatTimer forMode: NSEventTrackingRunLoopMode];
        return;
    }

    if (writeArmed) { writeArmed = false; [self setNeedsDisplay: YES]; }

    const int k = [self knobAt: p];
    if (k >= 0)
    {
        shown[k] = host->getParam (k);
        host->guiBeginEdit (k);
        if ([e clickCount] == 2) [self setParam: k value: defaultNorm (k)];
        dragParam = k;
        dragStartY = p.y;
        dragStartValue = shown[k];
    }
}

- (void) mouseDragged: (NSEvent*) e
{
    const NSPoint p = [self convertPoint: [e locationInWindow] fromView: nil];
    if (dragRock >= 0)
    {
        // dragging a rocker up / down steps it, 8 px a step, and stops the hold-repeat
        rockAcc += dragStartY - p.y;
        dragStartY = p.y;
        if (std::fabs (rockAcc) >= 8.0) { [self stopRepeat]; pressedDir = rockAcc > 0 ? 1 : -1; }
        while (rockAcc >= 8.0)  { rockAcc -= 8.0; [self rockStep: dragRock dir: +1]; }
        while (rockAcc <= -8.0) { rockAcc += 8.0; [self rockStep: dragRock dir: -1]; }
        return;
    }
    if (dragParam < 0 || ! host) return;
    const bool fine = ([e modifierFlags] & NSShiftKeyMask) != 0;
    const CGFloat perPixel = fine ? 1.0 / 1000.0 : 1.0 / 200.0;
    [self setParam: dragParam value: (float) (dragStartValue + (dragStartY - p.y) * perPixel)];
}

- (void) mouseUp: (NSEvent*) e
{
    (void) e;
    if (dragParam >= 0 && host) host->guiEndEdit (dragParam);
    dragParam = -1;
    dragRock = -1;
    [self stopRepeat];
    if (pressedRock >= 0) { pressedRock = -1; pressedDir = 0; [self setNeedsDisplay: YES]; }
    if (pressedBtn >= 0) { pressedBtn = -1; [self setNeedsDisplay: YES]; }
}

- (void) scrollWheel: (NSEvent*) e
{
    const NSPoint p = [self convertPoint: [e locationInWindow] fromView: nil];
    if (! host) return;
    const CGFloat d = [e deltaY];
    if (d == 0.0) return;
    if (drop > 0.999)
    {
        const int dp = [self drawerParamAt: p];
        if (dp >= 0) [self stepParam: dp dir: d > 0 ? 1 : -1];
        return;
    }
    const int rk = [self rockAt: p];
    if (rk >= 0) { [self rockStep: rk dir: d > 0 ? 1 : -1]; return; }
    const int k = [self knobAt: p];
    if (k < 0) return;
    host->guiBeginEdit (k);
    [self setParam: k value: (float) (shown[k] + d * 0.01)];
    host->guiEndEdit (k);
}

@end

//==============================================================================
namespace tbsrv
{

void* editorOpen (void* parentView, EditorHost* host)
{
    NSView* parent = (NSView*) parentView;
    if (! parent || ! host) return 0;
    NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
    TBSRV2000PanelView* v = [[TBSRV2000PanelView alloc]
                               initWithFrame: NSMakeRect (0, 0, kEditorWidth, kEditorHeight) host: host];
    if (v) [parent addSubview: v];
    [pool release];
    return (void*) v;    // retained until editorClose
}

void editorClose (void* handle)
{
    TBSRV2000PanelView* v = (TBSRV2000PanelView*) handle;
    if (! v) return;
    NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
    [v shutdown];
    [v removeFromSuperview];
    [v release];
    [pool release];
}

} // namespace tbsrv
