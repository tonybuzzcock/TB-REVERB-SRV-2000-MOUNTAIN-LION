// Srv2000.h
// Roland SRV-2000 Digital Reverb (1985). The Service Notes give the whole analogue and
// converter path (Analog Board circuit, block diagram, timing chart) but say the gate
// array's DSP "is hard to describe" and leave it out, so the reverb itself is a
// behavioural model built from the User Manual's parameter descriptions.
//
// Signal path (Service Notes p.5-8, block diagram p.11):
//
//   in -+-> direct (unity) ------------------------------------------- x BALANCE (dir) --+
//       |                                                                                  +-> OUT L / R
//       +-> x INPUT -> LPF1 (10.25 kHz) -> pre-emphasis -> 16-bit A/D                     |
//                             @ 24.88 kHz (40.2 us): 3-band EQ -> reverb / non-linear /   |
//                             delay -> CH A, CH B -> x OUTPUT LEVEL -> 16-bit D/A ->      |
//                             S/H (de-emphasis) -> LPF2 / LPF3 (10.25 kHz) ---- x BALANCE (rev)
//
// The direct sound is never digitised, and in the plugin it always passes at unity.
// INPUT sets how hard the reverb's converters are driven and the reverb is brought back
// by the same amount after them, so it changes the converters' headroom (and grit), not
// the reverb's level. A DAW peak at 0 dBFS with INPUT at 0 dB lights the +6 LED, 8 dB
// below the converters' clip point.
//
// MONO / STEREO (a plugin switch):
//  - MONO ("true mono"): one unit, as the hardware: left + right summed into its single
//    input, its OUTPUT A (MONO) to both sides, the direct sound summed too.
//  - STEREO ("true stereo"): two units, one per side, each with its own reverb patterns.
//    The left input's reverb comes out mostly left (its CH A) with some on the right (its
//    CH B), and the right input's the other way round, so the image is kept and a centred
//    source gets a wide stereo reverb. The direct sound stays stereo. In DELAY mode each
//    side keeps its own echoes.
// Every value the documents don't fix is a named estimate in Srv2000.cpp, listed in the
// README.
//
// Parameters are set as the plugin's 0..1 values (Params.h). Plain C++98; buffers are
// allocated in prepare() only.

#ifndef TBSRV_SRV2000_H
#define TBSRV_SRV2000_H

#include "Blocks.h"
#include "../VST2/Params.h"

namespace tbsrv
{

class Srv2000
{
public:
    Srv2000();
    ~Srv2000();

    void prepare (double sampleRate);
    void reset();

    void  setParam (int index, float value);        // 0..1
    float getParam (int index) const { return tgt[index]; }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

    static int latencySamples() { return 0; }
    static double internalRate() { return 1.0 / 40.2e-6; }     // 24 876 Hz (timing chart, p.6)

    // The level LEDs: the higher of the converter input and the reverb output, in dB
    // relative to the unit's nominal level (0 dB LED), as the unit (User Manual p.11)
    float meterDb() const;

    // Introspection for the tests and the README
    static double inputGain (double dB) { return std::pow (10.0, dB / 20.0); }
    static void   balanceGains (double knob10, double& dir, double& rev);
    static double outputGain (double level99) { return level99 / 60.0; }
    double fdnBaseSeconds() const { return baseSec; }
    int    currentMode() const { return mode; }
    double hostFilterMagnitude (double f) const;      // LPF1 x LPF2 x droop, at the host rate

private:
    explicit Srv2000 (int voiceIndex);              // the second unit for STEREO
    Srv2000 (const Srv2000&);
    Srv2000& operator= (const Srv2000&);

    void init();
    // One host sample of the converter path and the unit's DSP: input -> wet CH A, CH B
    void wetSample (double x, double& wa, double& wb);

    enum { kLines = 16, kDiff = 4, kMaxEr = 40, kNlTaps = 128, kNlDiff = 3, kBlock = 32 };

    // One sample of the unit's DSP at the internal rate
    void tickInternal (double x, double& a, double& b);
    void tickReverb (double x, double& a, double& b);
    void tickNonLin (double x, double& a, double& b);
    void tickDelay (double x, double& a, double& b);

    void updateControls();          // every kBlock internal samples
    void configure();               // a new mode or Reverb Selection: sizes and tap patterns
    void setEq();
    void setDamping();
    void setEarly();
    void setNlTaps();
    void clearEngine();

    double rp (int p) const { return toReal (p, prm[p]); }
    int    ip (int p) const { return toIndex (p, prm[p]); }

    int voice;                      // 0, or 1 for the right-hand unit in STEREO
    Srv2000* twin;
    Smooth stS;                     // MONO 0 .. STEREO 1, crossfaded

    double fs, fsI, ratio;
    float  tgt[kNumParams];
    float  prm[kNumParams];
    bool   dirty;
    int    blockCount;

    // Configuration in use
    int mode, sel;
    bool roomSim;
    double baseSec;

    // Mute while the unit changes over (User Manual p.33)
    bool   swapPending;
    double fade, fadeStep;

    // Host-rate parts
    Smooth gIn, gDir, gRev;
    ChebyLowpass lpfIn, lpfA, lpfB;
    FirstOrderShelf preEmph, deEmA, deEmB;
    Biquad droopA, droopB;
    OnePole hpA, hpB;
    DelayLine hin, oA, oB;
    double acc;
    double peak, peakRel;

    // Internal: EQ (LOW shelving, MID and HI peaking)
    Biquad eqLow, eqMid, eqHi;
    Smooth outS;

    // Reverb mode
    DelayLine preLine, erLine;
    Smooth preS;
    Allpass diff[kDiff];
    DelayLine line[kLines];
    int    len[kLines];
    double g0[kLines], damp[kLines], lp[kLines];
    double inSign[kLines], outA[kLines], outB[kLines];
    double lateGain, plateGain, pdSamples;
    Smooth inGate;
    int    erN;
    int    erTapA[kMaxEr], erTapB[kMaxEr];
    double erGainA[kMaxEr], erGainB[kMaxEr];
    OnePole erLpA, erLpB;
    Biquad plateShelfA, plateShelfB;

    // Non-linear mode
    DelayLine nlLine;
    Allpass nlDiff[kNlDiff], nlPostA, nlPostB;
    int    nlTapA[kNlTaps], nlTapB[kNlTaps];
    double nlGainA[kNlTaps], nlGainB[kNlTaps];
    Smooth gateS, nlPreS;
    double nlShownGate, nlShownPre, nlShownTime;

    // Delay mode
    DelayLine dlyLine;
    Smooth dlyS;
};

} // namespace tbsrv

#endif
