// Params.h
// Parameter table shared by the DSP, the VST wrapper, the panel, the factory memories
// and the memory store.
//
// The SRV-2000 is a memory-based digital reverb: every memory holds the Reverb mode's
// parameters, the Non-linear mode's, the 3-band EQ of each mode, the Further Level
// parameters and which mode is in use (User Manual p.25). The plugin adds the factory
// test program's DELAY mode (Service Notes p.9) as a third mode with its own parameters
// (delay mode uses the Non-linear EQ, as on the unit).
//
// Order: front-panel knobs and switch, panel state (memory number, INFINITE, ADD ON),
// then everything a memory holds. New parameters go on the end, so saved sessions and
// memories keep working.
//
// Plain C++98, header only.

#ifndef TBSRV_PARAMS_H
#define TBSRV_PARAMS_H

#include <cmath>
#include <cstdio>
#include <cstring>

namespace tbsrv
{

enum Param
{
    // Front panel
    kInput = 0, kBalance, kBypass,
    // Panel state
    kMemory, kInfinite, kAddOn, kStereo,
    // Memory: mode and Room Simulate
    kMode, kRoomSim,
    // Reverb mode
    kPreDly, kRevTime, kHfDamp, kRevSel, kRevOut,
    // Further Level (reverb mode)
    kRD, kAtkGain, kAtkTime, kED, kErLvl,
    // Non-linear mode
    kNlPreDly, kNlTime, kGate, kNlOut,
    // Delay mode
    kDlyFb, kDlyTime, kDlyOut,
    // 3-band EQ, reverb mode: HI (Q, frequency, boost/cut), MID (same), LOW (frequency, boost/cut)
    kRHiQ, kRHiF, kRHiG, kRMidQ, kRMidF, kRMidG, kRLowF, kRLowG,
    // 3-band EQ, non-linear and delay modes
    kNHiQ, kNHiF, kNHiG, kNMidQ, kNMidF, kNMidG, kNLowF, kNLowG,
    kNumParams
};

enum { kFirstMemoryParam = kMode };

enum Mode { kModeReverb = 0, kModeNonLin, kModeDelay, kNumModes };

enum { kNumFactory = 32, kFirstUser = 33, kNumMemories = 99 };

// Reverb Selection, in the order Shift Button 5 steps through them (User Manual p.13)
enum RevSel { kR03 = 0, kR10, kR70, kR15, kR22, kR26, kR32, kR37, kH15, kH22, kH26, kH32, kH37, kPA, kPB, kNumRevSel };

const char* const kRevSelNames[kNumRevSel] = {
    "R0.3", "R1.0", "R7.0", "R15", "R22", "R26", "R32", "R37",
    "H15", "H22", "H26", "H32", "H37", "P-A", "P-B"
};

inline bool isRoom (int sel)  { return sel >= kR03 && sel <= kR37; }
inline bool isHall (int sel)  { return sel >= kH15 && sel <= kH37; }
inline bool isPlate (int sel) { return sel == kPA || sel == kPB; }

// The side of the cube in metres (rooms and halls; User Manual p.13)
inline double roomSide (int sel)
{
    static const double s[kNumRevSel] = { 0.3, 1.0, 7.0, 15.0, 22.0, 26.0, 32.0, 37.0,
                                          15.0, 22.0, 26.0, 32.0, 37.0, 0.0, 0.0 };
    return (sel >= 0 && sel < kNumRevSel) ? s[sel] : 0.0;
}

// Reverb-time limits for each Reverb Selection (User Manual p.15)
inline void revTimeLimits (int sel, double& lo, double& hi)
{
    switch (sel)
    {
        case kR03: lo = 0.1; hi = 0.5; break;
        case kR10: lo = 0.1; hi = 1.0; break;
        case kR70: lo = 0.1; hi = 6.0; break;
        case kR15: case kH15: lo = 0.1; hi = 30.0; break;
        case kR22: case kH22: lo = 0.2; hi = 50.0; break;
        case kR26: case kH26: lo = 0.3; hi = 70.0; break;
        case kR32: case kH32: lo = 0.4; hi = 90.0; break;
        default:   lo = 0.5; hi = 99.0; break;      // R37, H37, P-A, P-B
    }
}

// How a stored 0..1 value maps to the unit's value
enum Taper
{
    tLin,       // lo..hi, stepped by `step` on the rockers
    tLog,       // lo..hi on a log scale; the rockers walk a grid of `step` points
    tChoice,    // 0..hi as names
    tRevTime,   // reverb mode: 0.1..9.9 s in 0.1 s steps, 10..99 s in 1 s steps (189 values)
    tNlTime     // non-linear: -0.9..-0.1, 0.1..9.9, 10..99 s (198 values)
};

enum Unit { uNum, udB, uSigned, uKnob, uChoice, uSec, uKHz, uPct };

struct ParamInfo
{
    const char* vst;        // VST name, <= 8 characters
    const char* label;      // the panel's name for it (drawer, readout)
    int    taper;
    double lo, hi;
    int    unit;
    int    decimals;
    double step;            // rocker step (tLin) or grid points (tLog)
    double def;             // default in the unit's terms
    const char* const* choices;
};

const char* const kOnOff[2]     = { "OFF", "ON" };
const char* const kBypNames[2]  = { "In", "Bypass" };
const char* const kModeNames[3] = { "REVERB", "NON LNR", "DELAY" };
const char* const kStereoNames[2] = { "MONO", "STEREO" };

enum { kRevTimeSteps = 189, kNlTimeSteps = 198 };

const ParamInfo kInfo[kNumParams] = {
    // vst        label            taper     lo     hi      unit     dec step   def    choices
    { "Input",    "INPUT",         tLin,     -24,   12,     udB,     1,  0.5,   0,     0 },
    { "Balance",  "BALANCE",       tLin,     0,     10,     uKnob,   1,  0.1,   10,    0 },
    { "Bypass",   "BYPASS",        tChoice,  0,     1,      uChoice, 0,  1,     0,     kBypNames },
    { "Memory",   "MEMORY NO",     tLin,     1,     99,     uNum,    0,  1,     1,     0 },
    { "Infinit",  "INFINITE",      tChoice,  0,     1,      uChoice, 0,  1,     0,     kOnOff },
    { "AddOn",    "ADD ON",        tChoice,  0,     1,      uChoice, 0,  1,     0,     kOnOff },
    { "Stereo",   "MONO/STEREO",   tChoice,  0,     1,      uChoice, 0,  1,     1,     kStereoNames },

    { "Mode",     "MODE",          tChoice,  0,     2,      uChoice, 0,  1,     0,     kModeNames },
    { "RoomSim",  "ROOM SIM",      tChoice,  0,     1,      uChoice, 0,  1,     0,     kOnOff },

    { "PreDly",   "PRE DELAY",     tLin,     0,     160,    uNum,    0,  1,     40,    0 },
    { "RevTime",  "REV TIME",      tRevTime, 0.1,   99,     uSec,    1,  1,     3.0,   0 },
    { "HFDamp",   "HF DAMP",       tLin,     0.05,  1.0,    uNum,    2,  0.01,  0.53,  0 },
    { "RevSel",   "REV SEL",       tChoice,  0,     14,     uChoice, 0,  1,     kH37,  kRevSelNames },
    { "RevOut",   "OUTPUT",        tLin,     0,     99,     uNum,    0,  1,     60,    0 },

    { "RD",       "RD",            tLin,     0,     9,      uNum,    0,  1,     5,     0 },
    { "AtkGain",  "A",             tLin,     0,     9,      uNum,    0,  1,     1,     0 },
    { "AtkTime",  "AT",            tLin,     0,     9,      uNum,    0,  1,     8,     0 },
    { "ED",       "ED",            tLin,     0,     9,      uNum,    0,  1,     3,     0 },
    { "ERLevel",  "ER LEVEL",      tLin,     0,     99,     uNum,    0,  1,     30,    0 },

    { "NLPreDly", "PRE DELAY",     tLin,     0,     120,    uNum,    0,  1,     63,    0 },
    { "NLTime",   "REV TIME",      tNlTime,  -0.9,  99,     uSec,    1,  1,     2.5,   0 },
    { "Gate",     "GATE TIME",     tLin,     10,    450,    uNum,    0,  1,     223,   0 },
    { "NLOut",    "OUTPUT",        tLin,     0,     99,     uNum,    0,  1,     83,    0 },

    { "DlyFb",    "FEEDBACK",      tLin,     0,     120,    uPct,    0,  1,     30,    0 },
    { "DlyTime",  "DELAY TIME",    tLin,     10,    450,    uNum,    0,  1,     250,   0 },
    { "DlyOut",   "OUTPUT",        tLin,     0,     99,     uNum,    0,  1,     60,    0 },

    { "RHiQ",     "HI Q",          tLin,     0.2,   9.0,    uNum,    1,  0.1,   0.7,   0 },
    { "RHiF",     "HI FREQ",       tLog,     0.80,  9.99,   uKHz,    2,  88,    9.99,  0 },
    { "RHiG",     "HI B/C",        tLin,     -24,   12,     uSigned, 0,  1,     0,     0 },
    { "RMidQ",    "MID Q",         tLin,     0.2,   9.0,    uNum,    1,  0.1,   0.8,   0 },
    { "RMidF",    "MID FREQ",      tLog,     0.25,  9.99,   uKHz,    2,  128,   1.01,  0 },
    { "RMidG",    "MID B/C",       tLin,     -24,   12,     uSigned, 0,  1,     0,     0 },
    { "RLowF",    "LOW FREQ",      tLog,     0.04,  1.00,   uKHz,    2,  30,    0.35,  0 },
    { "RLowG",    "LOW B/C",       tLin,     -24,   12,     uSigned, 0,  1,     0,     0 },

    { "NHiQ",     "HI Q",          tLin,     0.2,   9.0,    uNum,    1,  0.1,   0.9,   0 },
    { "NHiF",     "HI FREQ",       tLog,     0.80,  9.99,   uKHz,    2,  88,    7.04,  0 },
    { "NHiG",     "HI B/C",        tLin,     -24,   12,     uSigned, 0,  1,     0,     0 },
    { "NMidQ",    "MID Q",         tLin,     0.2,   9.0,    uNum,    1,  0.1,   0.3,   0 },
    { "NMidF",    "MID FREQ",      tLog,     0.25,  9.99,   uKHz,    2,  128,   1.01,  0 },
    { "NMidG",    "MID B/C",       tLin,     -24,   12,     uSigned, 0,  1,     0,     0 },
    { "NLowF",    "LOW FREQ",      tLog,     0.04,  1.00,   uKHz,    2,  30,    0.29,  0 },
    { "NLowG",    "LOW B/C",       tLin,     -24,   12,     uSigned, 0,  1,     0,     0 },
};

inline double clamp01 (double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }

// Reverb times as table indices
inline double revTimeAt (int i)
{
    if (i < 0) i = 0;
    if (i > kRevTimeSteps - 1) i = kRevTimeSteps - 1;
    return i < 99 ? (i + 1) * 0.1 : 10.0 + (i - 99);
}
inline int revTimeIndex (double s)
{
    if (s < 9.95) { int i = (int) std::floor (s * 10.0 + 0.5) - 1; return i < 0 ? 0 : i; }
    int i = 99 + (int) std::floor (s - 10.0 + 0.5);
    return i > kRevTimeSteps - 1 ? kRevTimeSteps - 1 : (i < 99 ? 99 : i);
}
inline double nlTimeAt (int i)
{
    if (i < 0) i = 0;
    if (i > kNlTimeSteps - 1) i = kNlTimeSteps - 1;
    if (i < 9)   return -0.9 + i * 0.1;
    if (i < 108) return (i - 8) * 0.1;
    return 10.0 + (i - 108);
}
inline int nlTimeIndex (double s)
{
    if (s < 0.0)
    {
        int i = (int) std::floor ((s + 0.9) * 10.0 + 0.5);
        return i < 0 ? 0 : (i > 8 ? 8 : i);
    }
    if (s < 9.95) { int i = 8 + (int) std::floor (s * 10.0 + 0.5); return i < 9 ? 9 : i; }
    int i = 108 + (int) std::floor (s - 10.0 + 0.5);
    return i > kNlTimeSteps - 1 ? kNlTimeSteps - 1 : (i < 108 ? 108 : i);
}

inline int tableSteps (int p) { return kInfo[p].taper == tRevTime ? kRevTimeSteps : kNlTimeSteps; }

// 0..1 -> the unit's value (choices: index as a double)
inline double toReal (int p, double v)
{
    const ParamInfo& i = kInfo[p];
    v = clamp01 (v);
    switch (i.taper)
    {
        case tLog:     return i.lo * std::pow (i.hi / i.lo, v);
        case tChoice:  return std::floor (v * i.hi + 0.5);
        case tRevTime: return revTimeAt ((int) std::floor (v * (kRevTimeSteps - 1) + 0.5));
        case tNlTime:  return nlTimeAt ((int) std::floor (v * (kNlTimeSteps - 1) + 0.5));
        default:
        {
            double r = i.lo + (i.hi - i.lo) * v;
            if (i.unit != uKnob && i.unit != udB) r = std::floor (r / i.step + 0.5) * i.step;   // the unit's steps
            if (r < i.lo) r = i.lo;
            if (r > i.hi) r = i.hi;
            return r;
        }
    }
}

inline double toNorm (int p, double r)
{
    const ParamInfo& i = kInfo[p];
    switch (i.taper)
    {
        case tLog:     if (r <= i.lo) return 0.0; return clamp01 (std::log (r / i.lo) / std::log (i.hi / i.lo));
        case tChoice:  return i.hi > 0 ? clamp01 (r / i.hi) : 0.0;
        case tRevTime: return (double) revTimeIndex (r) / (kRevTimeSteps - 1);
        case tNlTime:  return (double) nlTimeIndex (r) / (kNlTimeSteps - 1);
        default:       return clamp01 ((r - i.lo) / (i.hi - i.lo));
    }
}

inline int   toIndex (int p, double v) { return (int) std::floor (toReal (p, v) + 0.5); }
inline bool  isOn (float v) { return v >= 0.5f; }
inline float defaultNorm (int p) { return (float) toNorm (p, kInfo[p].def); }

inline int   memoryNumber (float v) { return toIndex (kMemory, v); }
inline float memoryValue (int n)    { return (float) toNorm (kMemory, n); }
inline int   modeIndex (float v)    { return toIndex (kMode, v); }
inline int   revSelIndex (float v)  { return toIndex (kRevSel, v); }

// Reverb time as the unit runs it: within the limits of the Reverb Selection
inline double clampRevTime (double t, int sel)
{
    double lo, hi;
    revTimeLimits (sel, lo, hi);
    return t < lo ? lo : (t > hi ? hi : t);
}

// The unit's display of a value: "3.0", "30", "-0.9", "0.53", "H37", "7.68", "+5"
inline void formatReal (int p, double r, char* out, int size)
{
    const ParamInfo& i = kInfo[p];
    char b[32];
    switch (i.unit)
    {
        case uChoice:
        {
            int k = (int) std::floor (r + 0.5);
            if (k < 0) k = 0;
            if (k > (int) i.hi) k = (int) i.hi;
            std::snprintf (b, sizeof (b), "%s", i.choices[k]);
            break;
        }
        case uSec:
            if (r >= 9.95) std::snprintf (b, sizeof (b), "%.0f", r);
            else           std::snprintf (b, sizeof (b), "%.1f", r);
            break;
        case uKHz:    std::snprintf (b, sizeof (b), "%.2f", r); break;
        case udB:     std::snprintf (b, sizeof (b), "%+.1f", r); break;
        case uSigned:
        {
            const int a = (int) std::floor (r + 0.5);
            std::snprintf (b, sizeof (b), a > 0 ? "+%d" : "%d", a);
            break;
        }
        case uKnob:   std::snprintf (b, sizeof (b), "%.1f", r); break;
        default:      std::snprintf (b, sizeof (b), "%.*f", i.decimals, r); break;
    }
    std::strncpy (out, b, (size_t) size - 1);
    out[size - 1] = 0;
}

inline void formatParam (int p, float v, char* out, int size) { formatReal (p, toReal (p, v), out, size); }

// Units for the host's label
inline const char* unitLabel (int p)
{
    switch (kInfo[p].unit)
    {
        case udB:  return "dB";
        case uSec: return "s";
        case uKHz: return "kHz";
        case uPct: return "%";
        case uSigned: return "dB";
        default: break;
    }
    if (p == kPreDly || p == kNlPreDly || p == kGate || p == kDlyTime) return "ms";
    return "";
}

// One rocker step (dir = +1 / -1, coarse = ten steps) from value v
inline float stepParam (int p, float v, int dir)
{
    const ParamInfo& i = kInfo[p];
    switch (i.taper)
    {
        case tChoice:
        {
            int k = toIndex (p, v) + dir;
            if (k < 0) k = 0;
            if (k > (int) i.hi) k = (int) i.hi;
            return (float) toNorm (p, k);
        }
        case tRevTime: case tNlTime:
        {
            const int n = tableSteps (p);
            int k = (int) std::floor (clamp01 (v) * (n - 1) + 0.5) + dir;
            if (k < 0) k = 0;
            if (k > n - 1) k = n - 1;
            return (float) k / (float) (n - 1);
        }
        case tLog:
        {
            const double n = i.step - 1.0;
            double k = std::floor (clamp01 (v) * n + 0.5) + dir;
            if (k < 0) k = 0;
            if (k > n) k = n;
            return (float) (k / n);
        }
        default:
        {
            double r = toReal (p, v);
            r = std::floor (r / i.step + 0.5) * i.step + dir * i.step;
            if (r < i.lo) r = i.lo;
            if (r > i.hi) r = i.hi;
            return (float) toNorm (p, r);
        }
    }
}

// The EQ parameters of a mode (reverb, or non-linear / delay)
inline int eqBase (int mode) { return mode == kModeReverb ? kRHiQ : kNHiQ; }

//==============================================================================
// Room Simulate (User Manual p.16): with the button on, every parameter but the output
// level follows the Reverb Selection, set to values "worked out to make the natural
// reverberation". Roland didn't publish them; these are estimates from the cube's size
// (Sabine-like reverb times, the first reflection's distance as pre delay) and the
// Standard Level further parameters the factory memories use for each kind of room.
struct NaturalSettings
{
    double preDelay, revTime, hfDamp;
    int rd, atkGain, atkTime, ed, erLevel;
};

inline NaturalSettings roomSimulate (int sel)
{
    NaturalSettings n;
    const double L = roomSide (sel);
    if (isHall (sel))
    {
        n.preDelay = std::floor (L + 0.5);
        n.revTime = 0.085 * L;
        n.hfDamp = 0.53;
        n.rd = 5; n.atkGain = 1; n.atkTime = 8; n.ed = 3; n.erLevel = 30;
    }
    else if (isRoom (sel))
    {
        n.preDelay = std::floor (0.9 * L + 0.5);
        n.revTime = 0.3 + 0.05 * L;
        n.hfDamp = 0.60;
        if (L < 10.0) { n.rd = 7; n.atkGain = 7; n.atkTime = 2; n.ed = 7; n.erLevel = 40; }
        else          { n.rd = 7; n.atkGain = 6; n.atkTime = 2; n.ed = 6; n.erLevel = 40; }
    }
    else
    {
        n.preDelay = sel == kPA ? 20.0 : 10.0;
        n.revTime = sel == kPA ? 2.0 : 2.5;
        n.hfDamp = sel == kPA ? 0.66 : 0.60;
        n.rd = 7; n.atkGain = 3; n.atkTime = 5; n.ed = 6; n.erLevel = 30;
    }
    n.revTime = std::floor (clampRevTime (n.revTime, sel) * 10.0 + 0.5) / 10.0;
    if (n.revTime < 0.1) n.revTime = 0.1;
    return n;
}

// Parameters Room Simulate sets (and locks while it's on)
inline bool roomSimLocked (int p)
{
    return p == kPreDly || p == kRevTime || p == kHfDamp || (p >= kRD && p <= kErLvl) || (p >= kRHiQ && p <= kRLowG);
}

} // namespace tbsrv

#endif
