// Factory.cpp
// User Manual, Example Settings (p.43-48), memory numbers 1-32.

#include "Factory.h"

namespace tbsrv
{

#define R kModeReverb
#define N kModeNonLin

const FactoryMemory kFactory[kNumFactory] = {
    //  name                   mode  p1   p2    p3    sel   out   HI Q  HI f  HI g  MID Q MID f MID g LOW f LOW g   RD A AT ED LVL
    { "VOCAL I",               R,    40,  3.0,  0.53, kH37, 60, { 0.7, 7.68, -6,   0.8,  0.72, +2,   0.32, +3  }, { 5, 1, 8, 3, 30 } },
    { "VOCAL II",              R,    20,  2.0,  0.66, kPA,  60, { 0.5, 7.04, -3,   0.8,  1.01,  0,   0.10, -3  }, { 7, 3, 5, 6, 30 } },
    { "LARGE HALL",            R,    32,  2.7,  0.51, kH37, 50, { 0.5, 9.99, -6,   0.8,  0.80, +3,   0.35, -6  }, { 5, 1, 8, 3, 30 } },
    { "MEDIUM HALL (I)",       R,    23,  2.0,  0.54, kH26, 55, { 0.5, 9.99, -5,   0.8,  0.80, +3,   0.35, -4  }, { 5, 1, 8, 3, 30 } },
    { "SMALL HALL",            R,    13,  1.4,  0.53, kH15, 60, { 0.3, 9.99, -2,   1.0,  1.01,  0,   0.35, -2  }, { 5, 1, 8, 3, 30 } },
    { "LARGE ROOM (I)",        R,    35,  2.0,  0.66, kR37, 50, { 1.6, 9.99, -6,   0.8,  0.80,  0,   0.35, -6  }, { 7, 6, 2, 6, 40 } },
    { "MEDIUM ROOM (I)",       R,    19,  1.7,  0.59, kR22, 56, { 0.5, 9.99, -5,   0.9,  1.01,  0,   0.48, -4  }, { 7, 6, 2, 6, 40 } },
    { "SMALL ROOM (I)",        R,     7,  1.3,  0.54, kR70, 60, { 0.4, 9.99, -4,   1.0,  1.01,  0,   0.48, -4  }, { 7, 7, 2, 7, 40 } },
    { "CLEAR PLATE",           R,    27,  2.0,  0.61, kPA,  60, { 6.0, 9.99, +5,   1.1,  6.26, -6,   0.39, -2  }, { 7, 3, 5, 6, 30 } },
    { "TUNNEL",                R,   120,  3.0,  0.30, kPA,  60, { 0.7, 9.99, -8,   0.8,  1.39, +2,   0.35, -6  }, { 7, 3, 5, 6, 30 } },
    { "CONCRETE PIPE",         R,   120,  3.0,  0.28, kR70, 60, { 0.7, 9.99, -8,   0.6,  1.39, +2,   0.35, -4  }, { 7, 7, 2, 7, 40 } },
    { "LARGE CHAPEL",          R,    72,  3.0,  0.38, kR37, 60, { 1.0, 9.99, -8,   0.6,  1.39, +2,   0.35, -4  }, { 7, 6, 2, 6, 40 } },
    { "BASIN",                 R,     0,  0.3,  0.33, kR03, 34, { 0.7, 4.55, +6,   1.0,  1.16, +5,   1.00, +12 }, { 7, 9, 0, 9, 40 } },
    { "OUTDOOR THEATER",       R,    80,  0.8,  0.75, kH37, 60, { 1.0, 9.99, -12,  0.2,  3.71, -4,   0.26, -4  }, { 5, 1, 8, 3, 30 } },
    { "NON LINEAR",            N,    63,  2.5,  223,  0,    83, { 0.9, 7.04, +5,   0.3,  1.01, -7,   0.29, +7  }, { 0, 0, 0, 0, 0 } },
    { "NON LINEAR (INVERSE)",  N,    10, -0.9,  223,  0,    83, { 0.9, 7.04, +5,   0.3,  1.01, -7,   0.29, +7  }, { 0, 0, 0, 0, 0 } },
    { "SMALL ROOM (II)",       R,    16,  0.6,  0.65, kR70, 75, { 0.7, 7.68, -6,   0.8,  1.01,  0,   0.10, -3  }, { 5, 9, 9, 9, 48 } },
    { "MEDIUM HALL (II)",      R,    21,  1.4,  0.54, kH22, 75, { 0.5, 9.99, -2,   0.8,  0.80, +3,   0.35, -4  }, { 5, 1, 8, 3, 20 } },
    { "SLAP BACK",             R,    95,  0.5,  1.00, kR22, 55, { 0.7, 9.99, -8,   0.6,  1.39, +2,   0.35, -4  }, { 5, 9, 9, 9, 58 } },
    { "MEDIUM BRIGHT ROOM",    R,     0,  1.2,  0.50, kR22, 65, { 0.4, 9.99,  0,   4.4,  0.80, -2,   0.35, -2  }, { 6, 9, 9, 7, 66 } },
    { "CONCERT HALL",          R,    27,  3.4,  0.47, kH37, 90, { 0.7, 7.68, -6,   0.8,  0.72, +3,   0.32, +3  }, { 8, 7, 1, 0, 66 } },
    { "LIVE ROOM",             R,    16,  1.1,  0.43, kR70, 65, { 0.5, 7.04, +2,   0.8,  1.01, -1,   0.10, -4  }, { 0, 9, 9, 2, 66 } },
    { "SMALL BRIGHT HALL",     R,     0,  0.6,  0.83, kH26, 60, { 0.5, 9.99, +2,   0.8,  0.80, +3,   0.35, -4  }, { 8, 9, 9, 0, 66 } },
    { "LARGE ROOM (II)",       R,    19,  1.7,  0.59, kR22, 99, { 0.5, 9.99, -4,   0.9,  1.01,  0,   0.35, -4  }, { 7, 6, 2, 6, 27 } },
    { "REFLECTIONS",           R,    32,  1.5,  0.91, kR37, 99, { 1.6, 9.99, -6,   0.8,  0.80,  0,   0.35, -6  }, { 1, 9, 9, 2, 66 } },
    { "DIGITAL CHAMBER",       R,     0,  0.9,  0.57, kPB,  99, { 1.6, 9.99,  0,   0.8,  0.26, +1,   0.35,  0  }, { 4, 6, 2, 9, 30 } },
    { "REVERB #1",             R,    72,  30,   0.38, kR37, 85, { 1.0, 9.99, -8,   0.6,  0.39, +2,   0.35, -4  }, { 7, 6, 2, 6, 27 } },
    { "MEDIUM ROOM (II)",      R,    15,  0.6,  0.88, kR70, 99, { 1.6, 9.99, +2,   0.8,  0.26, +1,   0.35,  0  }, { 7, 6, 2, 6, 26 } },
    { "DELAY SMALL HALL",      R,    70,  0.8,  0.75, kH37, 99, { 1.0, 9.99, -12,  0.2,  3.71, -4,   0.26, -4  }, { 5, 1, 8, 1, 59 } },
    { "DIGITAL TAJ MAHAL",     R,   160,  4.0,  0.86, kH37, 99, { 0.5, 7.25, +1,   0.8,  1.01,  0,   0.10, -7  }, { 9, 7, 9, 1, 53 } },
    { "DRUM GATE",             N,     0,  2.0,  217,  0,    80, { 0.9, 7.25, +1,   0.3,  0.78, +6,   0.29, +3  }, { 0, 0, 0, 0, 0 } },
    { "BACKWARDS REVERB",      N,     0, -0.9,  404,  0,    99, { 0.9, 7.25, +1,   0.3,  0.78, +6,   0.32, +5  }, { 0, 0, 0, 0, 0 } },
};

#undef R
#undef N

void factoryValues (int index, float values[kNumParams])
{
    if (index < 0) index = 0;
    if (index >= kNumFactory) index = kNumFactory - 1;
    const FactoryMemory& m = kFactory[index];
    for (int p = kFirstMemoryParam; p < kNumParams; ++p) values[p] = defaultNorm (p);
    values[kMode] = (float) toNorm (kMode, m.mode);
    values[kRoomSim] = (float) toNorm (kRoomSim, 0);
    int eq = kRHiQ;
    if (m.mode == kModeReverb)
    {
        values[kPreDly]  = (float) toNorm (kPreDly, m.p1);
        values[kRevTime] = (float) toNorm (kRevTime, m.p2);
        values[kHfDamp]  = (float) toNorm (kHfDamp, m.p3);
        values[kRevSel]  = (float) toNorm (kRevSel, m.sel);
        values[kRevOut]  = (float) toNorm (kRevOut, m.out);
        values[kRD]      = (float) toNorm (kRD, m.fl[0]);
        values[kAtkGain] = (float) toNorm (kAtkGain, m.fl[1]);
        values[kAtkTime] = (float) toNorm (kAtkTime, m.fl[2]);
        values[kED]      = (float) toNorm (kED, m.fl[3]);
        values[kErLvl]   = (float) toNorm (kErLvl, m.fl[4]);
    }
    else
    {
        values[kNlPreDly] = (float) toNorm (kNlPreDly, m.p1);
        values[kNlTime]   = (float) toNorm (kNlTime, m.p2);
        values[kGate]     = (float) toNorm (kGate, m.p3);
        values[kNlOut]    = (float) toNorm (kNlOut, m.out);
        eq = kNHiQ;
    }
    for (int k = 0; k < 8; ++k) values[eq + k] = (float) toNorm (eq + k, m.eq[k]);
}

} // namespace tbsrv
