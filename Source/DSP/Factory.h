// Factory.h
// The SRV-2000's 32 preprogrammed memories, as printed in the User Manual's Example
// Settings (p.43-48). Each memory gives one mode's settings: the reverb-mode memories
// their reverb, EQ and Further Level; the non-linear ones (15, 16, 31, 32) their
// non-linear settings and EQ. The other mode's parameters take the plugin's defaults,
// and DELAY (the test program's mode) its defaults.

#ifndef TBSRV_FACTORY_H
#define TBSRV_FACTORY_H

#include "../VST2/Params.h"

namespace tbsrv
{

struct FactoryMemory
{
    const char* name;
    int mode;                       // kModeReverb or kModeNonLin
    // Reverb: pre delay, reverb time, HF damp, Reverb Selection, output
    // Non-linear: pre delay, reverb time, gate time, (unused), output
    double p1, p2, p3; int sel; double out;
    // EQ: HI Q, HI freq (kHz), HI boost/cut, MID Q, MID freq, MID boost/cut, LOW freq, LOW boost/cut
    double eq[8];
    // Further Level: RD, A, AT, ED, ER level (reverb mode only)
    int fl[5];
};

extern const FactoryMemory kFactory[kNumFactory];

// Every memory parameter (kMode..) for factory memory 0..31. Other entries are left alone.
void factoryValues (int index, float values[kNumParams]);

} // namespace tbsrv

#endif
