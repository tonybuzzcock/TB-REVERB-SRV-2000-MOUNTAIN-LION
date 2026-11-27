// editor_test.mm  (macOS only)
// Loads the built plugin, opens its panel in an offscreen window the way a host does,
// renders screenshots, drives the controls with synthetic mouse events at their drawn
// positions (knobs, rockers, buttons, readout, drawer), checks host automation messages
// and the memory file, and closes it again.
//
//   editor_test <plugin binary> <output dir for PNGs>

#import <Cocoa/Cocoa.h>

#include "../Source/VST2/vst2_abi.h"
#include "../Source/VST2/Params.h"
#include "../Source/VST2/Editor.h"

#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace tbsrv;

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (! ok) ++failures;
}

static int automateCalls = 0, beginCalls = 0, endCalls = 0;
static VstIntPtr VST_CALL hostCallback (AEffect*, VstInt32 opcode, VstInt32, VstIntPtr, void*, float)
{
    switch (opcode)
    {
        case audioMasterVersion:   return 2400;
        case audioMasterAutomate:  ++automateCalls; return 0;
        case audioMasterBeginEdit: ++beginCalls; return 1;
        case audioMasterEndEdit:   ++endCalls; return 1;
        default:                   return 0;
    }
}

typedef AEffect* (*EntryProc) (audioMasterCallback);

static VstIntPtr call (AEffect* e, VstInt32 op, VstInt32 idx = 0, VstIntPtr val = 0, void* ptr = 0, float opt = 0.0f)
{
    return e->dispatcher (e, op, idx, val, ptr, opt);
}

static NSData* renderPNG (NSView* v, const std::string& path)
{
    const NSRect b = [v bounds];
    NSBitmapImageRep* rep = [v bitmapImageRepForCachingDisplayInRect: b];
    [v cacheDisplayInRect: b toBitmapImageRep: rep];
    NSData* png = [rep representationUsingType: NSPNGFileType properties: [NSDictionary dictionary]];
    [png writeToFile: [NSString stringWithUTF8String: path.c_str()] atomically: YES];
    std::printf ("  wrote %s (%lu bytes)\n", path.c_str(), (unsigned long) [png length]);
    return png;
}

static void mouse (NSWindow* w, NSView* v, NSEventType type, NSPoint panelPt, int clicks = 1)
{
    const NSPoint wp = [v convertPoint: panelPt toView: nil];
    NSEvent* e = [NSEvent mouseEventWithType: type location: wp modifierFlags: 0 timestamp: 0
                                windowNumber: [w windowNumber] context: nil eventNumber: 0
                                  clickCount: clicks pressure: 1.0f];
    if (type == NSLeftMouseDown) [v mouseDown: e];
    else if (type == NSLeftMouseDragged) [v mouseDragged: e];
    else [v mouseUp: e];
}

static void click (NSWindow* w, NSView* v, CGFloat x, CGFloat y)
{
    mouse (w, v, NSLeftMouseDown, NSMakePoint (x, y));
    mouse (w, v, NSLeftMouseUp, NSMakePoint (x, y));
}

static void drag (NSWindow* w, NSView* v, CGFloat x, CGFloat y, CGFloat dy)
{
    mouse (w, v, NSLeftMouseDown, NSMakePoint (x, y));
    const int steps = 5;
    for (int k = 1; k <= steps; ++k) mouse (w, v, NSLeftMouseDragged, NSMakePoint (x, y + dy * k / steps));
    mouse (w, v, NSLeftMouseUp, NSMakePoint (x, y + dy));
}

static void pump (double secs)
{
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: secs]];
}

static NSTextField* nameBox (NSView* panel)
{
    NSTextField* f = nil;
    for (NSView* sv in [panel subviews]) if ([sv isKindOfClass: [NSTextField class]]) f = (NSTextField*) sv;
    return f;
}

static bool fileHas (const std::string& path, const char* what)
{
    FILE* f = std::fopen (path.c_str(), "r");
    if (! f) return false;
    static char ln[8192];
    bool found = false;
    while (std::fgets (ln, sizeof (ln), f)) if (std::strstr (ln, what)) found = true;
    std::fclose (f);
    return found;
}

static double real (AEffect* e, int p) { return toReal (p, e->getParameter (e, p)); }
static int mem (AEffect* e) { return memoryNumber (e->getParameter (e, kMemory)); }

// Control positions, as drawn by PanelView.mm
#define IN_KNOB    112, 172
#define BAL_KNOB   236, 172
#define B_MODE     104, 286
#define B_EQ       220, 286
#define B_FURTHER  336, 286
#define B_ROOMSIM  104, 342
#define B_WRITE    220, 342
#define B_INFINITE 336, 342
#define B_BYPASS   1012, 286
#define B_ADDON    302, 447
#define B_MONO     406, 447
#define B_STEREO   486, 447
#define READOUT    800, 447
#define DRAWER     142, 447
static CGFloat rockX (int k) { return 466.0 + 88.0 * k; }
static const CGFloat kRockUp = 282.0, kRockDown = 350.0;     // the halves' outer edges

static void rockUp (NSWindow* w, NSView* v, int k)   { click (w, v, rockX (k), kRockUp); }
static void rockDown (NSWindow* w, NSView* v, int k) { click (w, v, rockX (k), kRockDown); }

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("usage: %s <plugin binary> <png dir>\n", argv[0]); return 2; }
    setvbuf (stdout, 0, _IONBF, 0);
    NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
    [NSApplication sharedApplication];
    const std::string dir = argv[2];

    const std::string memFile = dir + "/test_memories/Memories.txt";
    setenv ("TBSRV_MEMORY_FILE", memFile.c_str(), 1);
    std::remove (memFile.c_str());

    void* lib = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
    if (! lib) { std::printf ("dlopen failed: %s\n", dlerror()); return 1; }
    EntryProc entry = (EntryProc) dlsym (lib, "VSTPluginMain");
    if (! entry) { std::printf ("no entry point\n"); return 1; }
    AEffect* e = entry (hostCallback);
    call (e, effOpen);
    call (e, effSetSampleRate, 0, 0, 0, 44100.0f);
    call (e, effMainsChanged, 0, 1);

    std::printf ("Editor\n");
    check ((e->flags & effFlagsHasEditor) != 0, "plugin reports a custom editor");
    ERect* r = 0;
    call (e, effEditGetRect, 0, 0, &r);
    check (r && r->right - r->left == kEditorWidth && r->bottom - r->top == kEditorHeight, "editor size as declared (1100 x 494, as TB SDX-330)");
    NSWindow* win = [[NSWindow alloc] initWithContentRect: NSMakeRect (0, 0, kEditorWidth, kEditorHeight)
                                                styleMask: NSBorderlessWindowMask backing: NSBackingStoreBuffered defer: NO];
    NSView* parent = [win contentView];
    check (call (e, effEditOpen, 0, 0, parent) == 1, "effEditOpen succeeds");
    check ([[parent subviews] count] == 1, "panel view added to the host's view");
    NSView* panel = [[parent subviews] count] ? [[parent subviews] objectAtIndex: 0] : nil;
    if (! panel) return 1;
    check (NSEqualSizes ([panel frame].size, NSMakeSize (kEditorWidth, kEditorHeight)), "panel has the declared size");
    NSData* pngIntro = renderPNG (panel, dir + "/panel_power_on.png");
    check ([pngIntro length] > 10000, "panel renders (power-on message)");
    [(id) panel performSelector: @selector (skipIntro)];
    renderPNG (panel, dir + "/panel_default.png");

    std::printf ("\nKnobs\n");
    {
        const int knobs[2] = { kInput, kBalance };
        const CGFloat kx[2] = { 112, 236 };
        bool all = true;
        for (int k = 0; k < 2; ++k)
        {
            for (int j = 0; j < 2; ++j) e->setParameter (e, knobs[j], 0.5f);
            beginCalls = endCalls = 0;
            drag (win, panel, kx[k], 172, -20.0);
            const float other = e->getParameter (e, knobs[1 - k]);
            if (std::fabs (e->getParameter (e, knobs[k]) - 0.6f) > 0.01f || other != 0.5f || beginCalls != 1 || endCalls != 1)
            { all = false; std::printf ("  knob %d: %.3f\n", knobs[k], e->getParameter (e, knobs[k])); }
        }
        check (all, "INPUT and BALANCE each turn on their own, with begin / automate / end");
        mouse (win, panel, NSLeftMouseDown, NSMakePoint (BAL_KNOB), 2);
        mouse (win, panel, NSLeftMouseUp, NSMakePoint (BAL_KNOB), 2);
        check (e->getParameter (e, kBalance) == defaultNorm (kBalance), "double-click resets a knob (BALANCE to fully REV)");
        e->setParameter (e, kInput, defaultNorm (kInput));
    }

    std::printf ("\nShift Button 1: memories\n");
    {
        check (mem (e) == 1, "starts on memory 1");
        rockUp (win, panel, 0);
        check (mem (e) == 2 && revSelIndex (e->getParameter (e, kRevSel)) == kPA, "up: 2 VOCAL II (P-A)");
        rockDown (win, panel, 0);
        rockDown (win, panel, 0);
        check (mem (e) == 99, "down from 1 wraps to 99");
        rockUp (win, panel, 0);
        for (int k = 0; k < 14; ++k) rockUp (win, panel, 0);
        check (mem (e) == 15 && modeIndex (e->getParameter (e, kMode)) == kModeNonLin, "15 NON LINEAR switches to the non-linear mode");
        pump (0.05);
        renderPNG (panel, dir + "/panel_memory_15.png");
        for (int k = 0; k < 12; ++k) rockDown (win, panel, 0);
        check (mem (e) == 3, "back to 3 LARGE HALL");
        drag (win, panel, rockX (0), kRockUp, -16.0);
        check (mem (e) == 6, "pressing the top half and dragging up two steps: 3 -> 6");
        drag (win, panel, rockX (0), kRockDown, 16.0);
        check (mem (e) == 3, "and the bottom half, dragged down: back to 3");
        pump (0.05);
        renderPNG (panel, dir + "/panel_memory_03.png");
    }

    std::printf ("\nShift Buttons 2-6: reverb parameters\n");
    {
        const double pd = real (e, kPreDly), rt = real (e, kRevTime), hf = real (e, kHfDamp);
        rockUp (win, panel, 1);
        check (real (e, kPreDly) == pd + 1, "2: PRE DELAY +1 ms");
        rockDown (win, panel, 2);
        check (std::fabs (real (e, kRevTime) - (rt - 0.1)) < 1e-6, "3: REV TIME -0.1 s");
        rockUp (win, panel, 3);
        check (std::fabs (real (e, kHfDamp) - (hf + 0.01)) < 1e-6, "4: HF DAMP +0.01");
        rockUp (win, panel, 4);
        check (revSelIndex (e->getParameter (e, kRevSel)) == kPA, "5: REV SEL H37 -> P-A");
        rockDown (win, panel, 4);
        rockDown (win, panel, 5);
        check (real (e, kRevOut) == 49, "6: OUTPUT 50 -> 49");
        // REV SEL down to R0.3 keeps the reverb time within its limit
        for (int k = 0; k < 14; ++k) rockDown (win, panel, 4);
        check (revSelIndex (e->getParameter (e, kRevSel)) == kR03 && real (e, kRevTime) <= 0.5, "R0.3: the reverb time falls to 0.5 s");
        pump (0.05);
        renderPNG (panel, dir + "/panel_basin_size.png");
        for (int k = 0; k < 12; ++k) rockUp (win, panel, 4);
        check (revSelIndex (e->getParameter (e, kRevSel)) == kH37, "and back up to H37");
        check (mem (e) == 3, "editing keeps the memory number");
        pump (0.05);
        renderPNG (panel, dir + "/panel_edited.png");
    }

    std::printf ("\nROOM SIMULATE\n");
    {
        click (win, panel, B_ROOMSIM);
        check (isOn (e->getParameter (e, kRoomSim)), "ROOM SIMULATE on");
        const float pd = e->getParameter (e, kPreDly);
        rockUp (win, panel, 1);
        check (e->getParameter (e, kPreDly) == pd, "while it's on, PRE DELAY can't be edited");
        rockUp (win, panel, 5);
        check (real (e, kRevOut) == 50, "but OUTPUT can");
        pump (0.05);
        renderPNG (panel, dir + "/panel_room_simulate.png");
        click (win, panel, B_ROOMSIM);
        const NaturalSettings n = roomSimulate (kH37);
        check (! isOn (e->getParameter (e, kRoomSim)) && real (e, kPreDly) == n.preDelay && std::fabs (real (e, kRevTime) - n.revTime) < 1e-6,
               "off again: its natural values stay, as on the unit");
    }

    std::printf ("\nNON LINEAR and DELAY modes\n");
    {
        click (win, panel, B_MODE);
        check (modeIndex (e->getParameter (e, kMode)) == kModeNonLin, "REVERB / NON LNR / DELAY: non-linear");
        const double g = real (e, kGate);
        rockUp (win, panel, 3);
        check (real (e, kGate) == g + 1, "4: GATE TIME +1 ms");
        rockDown (win, panel, 2);
        pump (0.05);
        renderPNG (panel, dir + "/panel_non_linear.png");
        click (win, panel, B_MODE);
        check (modeIndex (e->getParameter (e, kMode)) == kModeDelay, "then DELAY");
        const double dt = real (e, kDlyTime), fb = real (e, kDlyFb);
        rockUp (win, panel, 3);
        rockUp (win, panel, 1);
        check (real (e, kDlyTime) == dt + 1 && real (e, kDlyFb) == fb + 1, "4: DELAY TIME, 2: FEEDBACK");
        pump (0.05);
        renderPNG (panel, dir + "/panel_delay.png");
        click (win, panel, B_MODE);
        check (modeIndex (e->getParameter (e, kMode)) == kModeReverb, "and back to REVERB");
    }

    std::printf ("\nEQUALIZER and FURTHER LEVEL displays\n");
    {
        click (win, panel, B_EQ);
        rockUp (win, panel, 1);                  // filter: HI -> MID
        const double g = real (e, kRMidG);
        rockUp (win, panel, 4);
        check (real (e, kRMidG) == g + 1, "EQ: 2 selects MID, 5 boosts it 1 dB");
        const double q = real (e, kRMidQ);
        rockUp (win, panel, 2);
        check (std::fabs (real (e, kRMidQ) - (q + 0.1)) < 1e-6, "3: Q +0.1");
        pump (0.05);
        renderPNG (panel, dir + "/panel_eq.png");
        click (win, panel, B_FURTHER);
        const double rd = real (e, kRD);
        rockUp (win, panel, 1);
        check (real (e, kRD) == rd + 1, "FURTHER: 2 is RD");
        pump (0.05);
        renderPNG (panel, dir + "/panel_further.png");
        click (win, panel, B_FURTHER);
    }

    std::printf ("\nWRITE and naming\n");
    {
        click (win, panel, B_WRITE);
        rockUp (win, panel, 0);                  // 33 -> 34
        pump (0.05);
        renderPNG (panel, dir + "/panel_write.png");
        click (win, panel, B_WRITE);
        check (mem (e) == 34, "written to 34 (factory 1-32 stay as they are), now the current memory");
        check (fileHas (memFile, "mem 34:"), "the memory file holds 34");
        NSTextField* f = nameBox (panel);
        check (f != nil, "writing opens a box over the readout to name it");
        if (f)
        {
            [f setStringValue: @"BIG SNARE HALL"];
            pump (0.05);
            renderPNG (panel, dir + "/panel_naming.png");
            [f sendAction: [f action] to: [f target]];
            pump (0.2);
        }
        check (fileHas (memFile, "name 34: BIG SNARE HALL"), "Return saves the name");
        check (nameBox (panel) == nil, "and the box goes away");
        click (win, panel, READOUT);
        f = nameBox (panel);
        check (f != nil && [[f stringValue] isEqualToString: @"BIG SNARE HALL"], "clicking the readout opens the name to edit");
        if (f)
        {
            [f setStringValue: @"SOMETHING ELSE"];
            [(id) panel control: f textView: nil doCommandBySelector: @selector (cancelOperation:)];
            pump (0.2);
        }
        check (fileHas (memFile, "name 34: BIG SNARE HALL"), "Esc keeps the old name");
        rockUp (win, panel, 0);
        e->setParameter (e, kBypass, 1.0f);
        rockDown (win, panel, 0);
        check (mem (e) == 34 && real (e, kRD) == 6 + 0, "the written memory comes back with its edits");
        check (e->getParameter (e, kBypass) >= 0.5f, "recalling a memory leaves BYPASS alone");
        e->setParameter (e, kBypass, 0.0f);
        pump (0.05);
        renderPNG (panel, dir + "/panel_written.png");
    }

    std::printf ("\nINFINITE, ADD ON, BYPASS\n");
    {
        click (win, panel, B_INFINITE);
        check (isOn (e->getParameter (e, kInfinite)), "INFINITE on");
        click (win, panel, B_ADDON);
        check (isOn (e->getParameter (e, kAddOn)), "ADD ON (strip) on");
        pump (0.05);
        renderPNG (panel, dir + "/panel_infinite.png");
        click (win, panel, B_ADDON);
        click (win, panel, B_INFINITE);
        check (! isOn (e->getParameter (e, kInfinite)) && ! isOn (e->getParameter (e, kAddOn)), "both off again");
        click (win, panel, B_BYPASS);
        check (e->getParameter (e, kBypass) >= 0.5f, "BYPASS latches in");
        const int n = 22050;
        std::vector<float> a (n), b (n), oa (n), ob (n);
        for (int i = 0; i < n; ++i) { a[i] = (float) (0.3 * std::sin (0.031 * i)); b[i] = (float) (0.2 * std::sin (0.017 * i)); }
        float* in[2] = { &a[0], &b[0] };
        float* out[2] = { &oa[0], &ob[0] };
        e->processReplacing (e, in, out, n);
        bool exact = true;
        for (int i = n / 2; i < n; ++i) if (oa[i] != a[i] || ob[i] != b[i]) exact = false;
        check (exact, "bypassed: the input comes out bit for bit");
        pump (0.1);
        renderPNG (panel, dir + "/panel_bypassed.png");
        click (win, panel, B_BYPASS);
        check (e->getParameter (e, kBypass) < 0.5f, "and out again");
    }

    std::printf ("\nMONO / STEREO\n");
    {
        check (isOn (e->getParameter (e, kStereo)), "powers on in STEREO (true stereo)");
        click (win, panel, B_MONO);
        check (! isOn (e->getParameter (e, kStereo)), "MONO: true mono");
        pump (0.05);
        renderPNG (panel, dir + "/panel_mono.png");
        const int n = 22050;
        std::vector<float> a (n), b (n, 0.0f), oa (n), ob (n);
        for (int i = 0; i < n; ++i) a[i] = (float) (0.3 * std::sin (0.031 * i));
        float* in[2] = { &a[0], &b[0] };
        float* out[2] = { &oa[0], &ob[0] };
        e->processReplacing (e, in, out, n);
        e->processReplacing (e, in, out, n);
        bool same = true;
        for (int i = 0; i < n; ++i) if (oa[i] != ob[i]) same = false;
        check (same, "MONO: both outputs the same, even with the input on the left only");
        click (win, panel, B_STEREO);
        check (isOn (e->getParameter (e, kStereo)), "STEREO again");
    }

    std::printf ("\nPARAMETERS drawer\n");
    {
        click (win, panel, DRAWER);
        pump (0.6);
        renderPNG (panel, dir + "/panel_drawer.png");
        const float p0 = e->getParameter (e, kPreDly);
        drag (win, panel, 255, 80, -20.0);           // REVERB: PRE DELAY
        check (std::fabs (e->getParameter (e, kPreDly) - (p0 + 0.1f)) < 0.01f, "the drawer's PRE DELAY knob turns it");
        const float d0 = e->getParameter (e, kDlyTime);
        drag (win, panel, 441, 172, -20.0);          // DELAY: DELAY TIME
        check (std::fabs (e->getParameter (e, kDlyTime) - (d0 + 0.1f)) < 0.01f, "the drawer's DELAY TIME knob turns it");
        const float lv = e->getParameter (e, kInput);
        drag (win, panel, IN_KNOB, -20.0);
        check (e->getParameter (e, kInput) == lv, "the drawer covers the face's controls");
        e->setParameter (e, kRoomSim, 1.0f);
        pump (0.1);
        renderPNG (panel, dir + "/panel_drawer_room_simulate.png");
        const float p1 = e->getParameter (e, kPreDly);
        drag (win, panel, 255, 80, -20.0);
        check (e->getParameter (e, kPreDly) == p1, "Room Simulate locks the drawer's reverb knobs too");
        e->setParameter (e, kRoomSim, 0.0f);
        click (win, panel, DRAWER);
        pump (0.6);
    }

    std::printf ("\nHost automation shows on the panel\n");
    {
        NSData* before = renderPNG (panel, dir + "/panel_before_host.png");
        e->setParameter (e, kBalance, 0.9f);
        e->setParameter (e, kRevSel, (float) toNorm (kRevSel, kPB));
        pump (0.3);
        NSData* after = renderPNG (panel, dir + "/panel_changed.png");
        check (! [after isEqualToData: before], "panel redraws after host changes");
        e->setParameter (e, kBalance, 0.5f);
    }

    std::printf ("\nLevel LEDs\n");
    {
        for (int guard = 0; guard < 120 && mem (e) != 21; ++guard)
        {
            if (mem (e) < 21) rockUp (win, panel, 0); else rockDown (win, panel, 0);
        }
        check (mem (e) == 21, "rockers reach 21 CONCERT HALL");
        NSData* quiet = renderPNG (panel, dir + "/panel_meter_off.png");
        const int n = 22050;
        std::vector<float> a (n), b (n), oa (n), ob (n);
        for (int i = 0; i < n; ++i) { a[i] = (float) (0.4 * std::sin (2.0 * 3.14159265358979 * 220.0 * i / 44100.0)); b[i] = a[i]; }
        float* in[2] = { &a[0], &b[0] };
        float* out[2] = { &oa[0], &ob[0] };
        e->processReplacing (e, in, out, n);
        pump (0.3);
        NSData* lit = renderPNG (panel, dir + "/panel_showcase.png");
        check (! [lit isEqualToData: quiet], "the level LEDs light with the input");
    }

    std::printf ("\nClose\n");
    call (e, effEditClose);
    check ([[parent subviews] count] == 0, "effEditClose removes the panel");
    check (call (e, effEditOpen, 0, 0, parent) == 1 && [[parent subviews] count] == 1, "reopens");
    call (e, effEditClose);
    call (e, effMainsChanged, 0, 0);
    call (e, effClose);
    [win release];
    [pool release];
    dlclose (lib);

    std::printf ("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL EDITOR CHECKS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
