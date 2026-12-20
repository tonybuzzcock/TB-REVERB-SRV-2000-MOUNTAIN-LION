// Srv2000.cpp
// See Srv2000.h for the signal path. Estimates (not fixed by the documents) are the named
// constants below; the README lists them.

#include "Srv2000.h"

#include <cstring>

namespace tbsrv
{

namespace
{
    // --- Converter path (Service Notes) ---------------------------------------------
    const double kLpfHz      = 10250.0;     // LPF1-3 cut-off (p.5-6)
    const double kPreZeroHz  = 603.44;      // pre-emphasis x1.77 at 1 kHz, x3.66 at 10 kHz (p.5)
    const double kPrePoleHz  = 2260.2;
    const double kDroopHz    = 7000.0;      // the D/A's sample-and-hold droop, about -2.4 dB at 10 kHz
    const double kDroopDb    = -3.2;
    const double kOutHpHz    = 20.0;        // coupling capacitors (response from 30 Hz, p.1)
    const double kNominalDb  = 14.0;        // full scale = nominal + 14 dB (-6 dBm max in at -20 dBm, p.10)
    // How the plugin's level meets the unit's: a DAW peak at 0 dBFS reaches the unit's
    // +6 LED, so the converters clip 8 dB above the DAW's full scale (as a real unit set
    // up with its input knob for a hot console)
    const double kHeadroomDb = 8.0;
    const double kStereoCross = 0.6;      // STEREO: each input's reverb on the far side (CH B), relative

    // --- Reverb (behavioural; User Manual p.13-24) -----------------------------------
    const double kRoomBase   = 0.55;        // FDN mean delay = side / 343 m/s x this
    const double kHallBase   = 0.75;        // halls: longer paths, lower density
    const double kPlateBaseA = 0.021;       // plates: fixed sizes (s)
    const double kPlateBaseB = 0.027;
    const double kLateGain   = 0.55;        // late reverb level at OUTPUT 60
    const double kErGain     = 1.2;         // early reflections at ER LEVEL 99
    const double kRoomErMs   = 1.4;         // ER window: ms per metre of the cube (rooms)
    const double kHallErMs   = 2.0;         // halls
    const double kPlateErMs  = 8.0;         // plates: one short cluster (ms)
    const double kDampHz     = 8000.0;      // HF DAMP sets the reverb time at 8 kHz (p.15)

    // --- Non-linear ------------------------------------------------------------------
    const double kNlGain     = 0.9;

    inline unsigned nextRand (unsigned& s) { s = s * 1664525u + 1013904223u; return s; }
    inline double rand01 (unsigned& s) { return (nextRand (s) >> 8) / 16777216.0; }

    inline double quant16 (double x)
    {
        if (x > 1.0) x = 1.0;
        if (x < -1.0) x = -1.0;
        return std::floor (x * 32767.0 + 0.5) / 32767.0;
    }

    inline double potTaper (double x) { return (std::exp (4.394 * x) - 1.0) / (std::exp (4.394) - 1.0); }

    // 16-point fast Walsh-Hadamard transform, scaled to be orthonormal
    inline void hadamard16 (double* v)
    {
        for (int h = 1; h < 16; h <<= 1)
            for (int i = 0; i < 16; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const double a = v[j], b = v[j + h];
                    v[j] = a + b; v[j + h] = a - b;
                }
        for (int i = 0; i < 16; ++i) v[i] *= 0.25;
    }
}

Srv2000::Srv2000() : voice (0), twin (0)
{
    init();
    twin = new Srv2000 (1);
}

Srv2000::Srv2000 (int voiceIndex) : voice (voiceIndex), twin (0)
{
    init();
}

Srv2000::~Srv2000() { delete twin; }

void Srv2000::init()
{
    fs = 44100.0; fsI = internalRate(); ratio = 0.5; dirty = true; blockCount = 0;
    mode = 0; sel = kH37; roomSim = false; baseSec = 0.08;
    swapPending = false; fade = 1.0; fadeStep = 0.01; acc = 0.0; peak = 0.0; peakRel = 0.999;
    lateGain = kLateGain; plateGain = 1.0; pdSamples = 0.0; erN = 4;
    nlShownGate = -1; nlShownPre = -1; nlShownTime = -99;
    for (int i = 0; i < kNumParams; ++i) tgt[i] = prm[i] = defaultNorm (i);
    for (int i = 0; i < kLines; ++i) { len[i] = 100; g0[i] = 0.0; damp[i] = 0.0; lp[i] = 0.0; inSign[i] = outA[i] = outB[i] = 0.0; }
    for (int k = 0; k < kMaxEr; ++k) { erTapA[k] = erTapB[k] = 1; erGainA[k] = erGainB[k] = 0.0; }
    for (int k = 0; k < kNlTaps; ++k) { nlTapA[k] = nlTapB[k] = 1; nlGainA[k] = nlGainB[k] = 0.0; }
}

//==============================================================================
void Srv2000::balanceGains (double knob10, double& dir, double& rev)
{
    // Dual-gang 10K "MN" (balance) pot, VR5: each side stays full over its own half
    const double b = clampd (knob10 / 10.0, 0.0, 1.0);
    dir = b <= 0.5 ? 1.0 : potTaper (2.0 * (1.0 - b));
    rev = b >= 0.5 ? 1.0 : potTaper (2.0 * b);
}

void Srv2000::prepare (double sampleRate)
{
    fs = sampleRate > 1000.0 ? sampleRate : 44100.0;
    fsI = internalRate();
    ratio = fsI / fs;

    lpfIn.set (kLpfHz, fs); lpfA.set (kLpfHz, fs); lpfB.set (kLpfHz, fs);
    preEmph.set (kPreZeroHz, kPrePoleHz, fs);
    deEmA.set (kPrePoleHz, kPreZeroHz, fs); deEmB.set (kPrePoleHz, kPreZeroHz, fs);
    droopA.highShelf (kDroopHz, kDroopDb, fs); droopB.copyCoefs (droopA);
    hpA.setLowpass (kOutHpHz, fs); hpB.setLowpass (kOutHpHz, fs);
    hin.allocate (64); oA.allocate (64); oB.allocate (64);
    gIn.setTime (0.01, fs); gDir.setTime (0.01, fs); gRev.setTime (0.01, fs);
    peakRel = std::exp (-1.0 / (0.35 * fs));

    preLine.allocate ((int) (0.17 * fsI) + 64);
    erLine.allocate ((int) (0.1 * fsI) + 64);
    for (int k = 0; k < kDiff; ++k) diff[k].allocate ((int) (0.03 * fsI));
    for (int i = 0; i < kLines; ++i) line[i].allocate ((int) (0.15 * fsI));
    nlLine.allocate ((int) (0.6 * fsI) + 64);
    for (int k = 0; k < kNlDiff; ++k) nlDiff[k].allocate ((int) (0.01 * fsI));
    nlPostA.allocate ((int) (0.01 * fsI)); nlPostB.allocate ((int) (0.01 * fsI));
    dlyLine.allocate ((int) (0.47 * fsI) + 64);

    preS.setTime (0.05, fsI); gateS.setTime (0.05, fsI); nlPreS.setTime (0.05, fsI);
    dlyS.setTime (0.08, fsI); inGate.setTime (0.02, fsI); outS.setTime (0.01, fsI);
    fadeStep = 1.0 / (0.006 * fsI);
    stS.setTime (0.02, fs);

    if (twin) twin->prepare (fs);
    reset();
}

void Srv2000::reset()
{
    if (twin) twin->reset();
    stS.snap (isOn (tgt[kStereo]) ? 1.0 : 0.0);
    for (int i = 0; i < kNumParams; ++i) prm[i] = tgt[i];
    mode = modeIndex (prm[kMode]);
    sel = revSelIndex (prm[kRevSel]);
    roomSim = isOn (prm[kRoomSim]);
    configure();
    clearEngine();
    lpfIn.reset(); lpfA.reset(); lpfB.reset();
    preEmph.reset(); deEmA.reset(); deEmB.reset();
    droopA.reset(); droopB.reset(); hpA.reset(); hpB.reset();
    hin.clear(); oA.clear(); oB.clear();
    acc = 0.0; peak = 0.0;
    double d, r;
    balanceGains (rp (kBalance), d, r);
    gIn.snap (inputGain (rp (kInput))); gDir.snap (d); gRev.snap (r);
    swapPending = false; fade = 1.0;
    dirty = true;
    updateControls();
    preS.snap (pdSamples);
    blockCount = 0;
}

void Srv2000::setParam (int index, float value)
{
    if (index < 0 || index >= kNumParams) return;
    if (! (value == value)) return;
    tgt[index] = (float) clamp01 (value);
    dirty = true;
    if (twin) twin->setParam (index, value);
}

//==============================================================================
void Srv2000::clearEngine()
{
    preLine.clear(); erLine.clear();
    for (int k = 0; k < kDiff; ++k) diff[k].clear();
    for (int i = 0; i < kLines; ++i) { line[i].clear(); lp[i] = 0.0; }
    erLpA.reset(); erLpB.reset(); plateShelfA.reset(); plateShelfB.reset();
    nlLine.clear();
    for (int k = 0; k < kNlDiff; ++k) nlDiff[k].clear();
    nlPostA.clear(); nlPostB.clear();
    dlyLine.clear();
    eqLow.reset(); eqMid.reset(); eqHi.reset();
    // smoothers to their targets
    preS.snap (pdSamples);
    gateS.snap (rp (kGate) * 0.001);
    nlPreS.snap (rp (kNlPreDly) * 0.001);
    dlyS.snap (rp (kDlyTime) * 0.001 * fsI);
    nlShownGate = -1.0;
}

void Srv2000::configure()
{
    // Size of the reverb for this Reverb Selection
    if (isPlate (sel))     baseSec = sel == kPA ? kPlateBaseA : kPlateBaseB;
    else if (isHall (sel)) baseSec = roomSide (sel) / 343.0 * kHallBase;
    else                   baseSec = roomSide (sel) / 343.0 * kRoomBase;

    // Feedback delay network: 16 lines spread over a 3:1 range (plates 2.3:1)
    unsigned seed = 2000u + (unsigned) sel * 7919u + (unsigned) voice * 104729u;
    const double lo = isPlate (sel) ? 0.6 : 0.5, hi = isPlate (sel) ? 1.4 : 1.5;
    for (int i = 0; i < kLines; ++i)
    {
        const double r = lo * std::pow (hi / lo, i / (double) (kLines - 1));
        // the second unit's lines are a little different, so the two reverbs don't share modes
        const double j = voice ? 1.0 + 0.037 * std::sin (1.7 * i + 0.4) : 1.0;
        int n = (int) std::floor (baseSec * r * j * fsI + 0.5);
        if (n < 3 + i) n = 3 + i;
        n |= 1;
        for (int j = 0; j < i; ++j) if (len[j] == n) n += 2;
        if (n > line[i].capacity() - 2) n = line[i].capacity() - 2;
        len[i] = n;
        inSign[i] = (nextRand (seed) & 0x400) ? 1.0 : -1.0;
        outA[i]   = (nextRand (seed) & 0x400) ? 1.0 : -1.0;
        outB[i]   = (nextRand (seed) & 0x400) ? 1.0 : -1.0;
    }
    // Input diffusers: rooms dense, halls lighter, plates dense and short
    static const double dl[kDiff] = { 0.031, 0.047, 0.071, 0.109 };
    for (int k = 0; k < kDiff; ++k)
    {
        double s = baseSec * dl[k];
        if (isPlate (sel)) s = 0.0005 + 0.0011 * k * k;
        diff[k].setLength ((int) std::floor (s * fsI + 0.5) + 1 + 2 * k);
    }
    plateGain = sel == kPB ? 1.35 : 1.0;
    plateShelfA.highShelf (3500.0, isPlate (sel) ? 3.0 : 0.0, fsI);
    plateShelfB.copyCoefs (plateShelfA);
}

void Srv2000::setEq()
{
    const int b = eqBase (mode);
    eqHi.peak  (toReal (b + 1, prm[b + 1]) * 1000.0, toReal (b + 0, prm[b + 0]), toReal (b + 2, prm[b + 2]), fsI);
    eqMid.peak (toReal (b + 4, prm[b + 4]) * 1000.0, toReal (b + 3, prm[b + 3]), toReal (b + 5, prm[b + 5]), fsI);
    eqLow.lowShelf (toReal (b + 6, prm[b + 6]) * 1000.0, toReal (b + 7, prm[b + 7]), fsI);
}

// The reverb's working values: stored, or Room Simulate's
namespace
{
    struct RevVals { double pd, rt, hfd; int rd, a, at, ed, erl; };
}

static RevVals reverbValues (const float* prm, int sel, bool roomSim)
{
    RevVals v;
    if (roomSim)
    {
        const NaturalSettings n = roomSimulate (sel);
        v.pd = n.preDelay; v.rt = n.revTime; v.hfd = n.hfDamp;
        v.rd = n.rd; v.a = n.atkGain; v.at = n.atkTime; v.ed = n.ed; v.erl = n.erLevel;
    }
    else
    {
        v.pd = toReal (kPreDly, prm[kPreDly]);
        v.rt = toReal (kRevTime, prm[kRevTime]);
        v.hfd = toReal (kHfDamp, prm[kHfDamp]);
        v.rd = toIndex (kRD, prm[kRD]); v.a = toIndex (kAtkGain, prm[kAtkGain]);
        v.at = toIndex (kAtkTime, prm[kAtkTime]); v.ed = toIndex (kED, prm[kED]);
        v.erl = toIndex (kErLvl, prm[kErLvl]);
    }
    v.rt = clampRevTime (v.rt, sel);
    return v;
}

void Srv2000::setDamping()
{
    const RevVals v = reverbValues (prm, sel, roomSim);
    const bool infinite = isOn (prm[kInfinite]) && mode == kModeReverb;
    const double w = kTwoPi * kDampHz / fsI, c = std::cos (w);
    for (int i = 0; i < kLines; ++i)
    {
        if (infinite) { g0[i] = 1.0; damp[i] = 0.0; continue; }
        const double m = len[i];
        const double gdc = std::pow (10.0, -3.0 * m / (v.rt * fsI));
        const double g8  = std::pow (10.0, -3.0 * m / (v.rt * v.hfd * fsI));
        const double R2 = (g8 / gdc) * (g8 / gdc);
        double a = 0.0;
        if (R2 < 0.999999)
        {
            const double p = 1.0 - R2 * c, q = 1.0 - R2;
            const double disc = p * p - q * q;
            a = (p - std::sqrt (disc > 0.0 ? disc : 0.0)) / q;
            a = clampd (a, 0.0, 0.995);
        }
        g0[i] = gdc;
        damp[i] = a;
    }
    // Diffusion: RD (reverberation density) 0..9
    double g = isPlate (sel) ? 0.60 + 0.025 * v.rd : (isHall (sel) ? 0.38 + 0.035 * v.rd : 0.50 + 0.035 * v.rd);
    for (int k = 0; k < kDiff; ++k) diff[k].setGain (g);
    // Level: long reverbs grow louder, but by half as many dB as a fixed input would give
    if (! infinite) lateGain = kLateGain * (v.rt > 2.0 ? std::pow (v.rt / 2.0, -0.25) : 1.0) * plateGain;
    pdSamples = v.pd * 0.001 * fsI;
}

void Srv2000::setEarly()
{
    const RevVals v = reverbValues (prm, sel, roomSim);
    double W;
    if (isPlate (sel))     W = kPlateErMs * 0.001;
    else if (isHall (sel)) W = roomSide (sel) * kHallErMs * 0.001;
    else                   W = roomSide (sel) * kRoomErMs * 0.001;
    if (W < 0.0015) W = 0.0015;
    erN = 4 + 4 * v.ed;
    if (erN > kMaxEr) erN = kMaxEr;
    const double tAtk = W * (0.05 + 0.1 * v.at);
    const double gAtk = 0.1 + 0.9 * v.a / 9.0;
    for (int side = 0; side < 2; ++side)
    {
        unsigned seed = 77u + (unsigned) sel * 131u + (unsigned) side * 50021u + (unsigned) voice * 7777u;
        double sum = 0.0;
        int* tap = side ? erTapB : erTapA;
        double* gain = side ? erGainB : erGainA;
        for (int k = 0; k < kMaxEr; ++k)
        {
            const double u = 0.03 + 0.97 * rand01 (seed);
            const double sgn = (nextRand (seed) & 0x400) ? 1.0 : -1.0;
            if (k >= erN) { gain[k] = 0.0; continue; }
            const double t = u * W;
            const double e = t < tAtk ? gAtk : 0.75 * std::exp (-2.5 * (t - tAtk) / W);
            int n = (int) std::floor (t * fsI + 0.5);
            tap[k] = n < 1 ? 1 : n;
            gain[k] = sgn * e;
            sum += e * e;
        }
        const double norm = (sum > 1e-9 ? 1.0 / std::sqrt (sum) : 0.0) * kErGain * v.erl / 99.0;
        for (int k = 0; k < erN; ++k) gain[k] *= norm;
    }
    const double fc = 2500.0 + 7500.0 * v.hfd;
    erLpA.setLowpass (fc, fsI); erLpB.setLowpass (fc, fsI);
}

void Srv2000::setNlTaps()
{
    const double G = gateS.y, pd = nlPreS.y, T = rp (kNlTime);
    if (std::fabs (G - nlShownGate) < 1e-6 && std::fabs (pd - nlShownPre) < 1e-6 && T == nlShownTime) return;
    nlShownGate = G; nlShownPre = pd; nlShownTime = T;
    for (int side = 0; side < 2; ++side)
    {
        unsigned seed = 4500u + (unsigned) side * 9973u + (unsigned) voice * 31337u;
        int* tap = side ? nlTapB : nlTapA;
        double* gain = side ? nlGainB : nlGainA;
        double sum = 0.0;
        for (int k = 0; k < kNlTaps; ++k)
        {
            const double u = (k + 0.5 + 0.8 * (rand01 (seed) - 0.5)) / kNlTaps;
            const double sgn = (nextRand (seed) & 0x400) ? 1.0 : -1.0;
            const double t = G * u;
            // positive: decays 60 dB over the reverb time; negative: grows towards the gate
            const double e = T > 0.0 ? std::pow (10.0, -3.0 * t / T) : std::pow (10.0, -3.0 * (G - t) / -T);
            int n = (int) std::floor ((pd + t) * fsI + 0.5);
            tap[k] = n < 1 ? 1 : n;
            gain[k] = sgn * e;
            sum += e * e;
        }
        const double norm = sum > 1e-12 ? kNlGain / std::sqrt (sum) : 0.0;
        for (int k = 0; k < kNlTaps; ++k) gain[k] *= norm;
    }
}

void Srv2000::updateControls()
{
    if (dirty)
    {
        for (int i = 0; i < kNumParams; ++i) prm[i] = tgt[i];
        dirty = false;
        const int m = modeIndex (prm[kMode]);
        const int s = revSelIndex (prm[kRevSel]);
        const bool r = isOn (prm[kRoomSim]);
        // A new mode or Reverb Selection mutes the reverb for an instant (User Manual p.33)
        if (m != mode || (m == kModeReverb && (s != sel || r != roomSim)))
            swapPending = true;
        if (! swapPending)
        {
            setEq();
            if (mode == kModeReverb) { setDamping(); setEarly(); }
        }
    }
    if (mode == kModeNonLin) setNlTaps();
}

//==============================================================================
void Srv2000::tickReverb (double x, double& a, double& b)
{
    const bool infinite = isOn (prm[kInfinite]);
    const double gate = inGate.tick (infinite ? (isOn (prm[kAddOn]) ? 1.0 : 0.0) : 1.0);
    x *= gate;

    // Early reflections, from the direct sound on
    erLine.write (x);
    double ea = 0.0, eb = 0.0;
    for (int k = 0; k < erN; ++k) { ea += erGainA[k] * erLine.tap (erTapA[k]); eb += erGainB[k] * erLine.tap (erTapB[k]); }
    ea = erLpA.lp (ea); eb = erLpB.lp (eb);

    // Later reverberation after the pre delay
    preLine.write (x);
    double y = preLine.read (preS.tick (pdSamples));
    for (int k = 0; k < kDiff; ++k) y = diff[k].tick (y);

    double v[kLines];
    for (int i = 0; i < kLines; ++i) v[i] = line[i].tap (len[i] - 1);
    hadamard16 (v);
    // Outputs are taken where the lines are fed, so the later reverberation starts right
    // after the pre delay (User Manual p.14) rather than one loop later
    double la = 0.0, lb = 0.0;
    for (int i = 0; i < kLines; ++i)
    {
        lp[i] = (1.0 - damp[i]) * v[i] + damp[i] * lp[i];
        double w = g0[i] * lp[i] + inSign[i] * y;
        if (w > 4.0) w = 4.0;                 // the unit's fixed-point arithmetic saturates
        if (w < -4.0) w = -4.0;
        line[i].write (w);
        la += outA[i] * w; lb += outB[i] * w;
    }
    la *= 0.25 * lateGain; lb *= 0.25 * lateGain;
    if (isPlate (sel)) { la = plateShelfA.tick (la); lb = plateShelfB.tick (lb); }
    a = ea + la;
    b = eb + lb;
}

void Srv2000::tickNonLin (double x, double& a, double& b)
{
    gateS.tick (rp (kGate) * 0.001);
    nlPreS.tick (rp (kNlPreDly) * 0.001);
    for (int k = 0; k < kNlDiff; ++k) x = nlDiff[k].tick (x);
    nlLine.write (x);
    double sa = 0.0, sb = 0.0;
    for (int k = 0; k < kNlTaps; ++k) { sa += nlGainA[k] * nlLine.tap (nlTapA[k]); sb += nlGainB[k] * nlLine.tap (nlTapB[k]); }
    a = nlPostA.tick (sa);
    b = nlPostB.tick (sb);
}

void Srv2000::tickDelay (double x, double& a, double& b)
{
    const double d = dlyS.tick (rp (kDlyTime) * 0.001 * fsI);
    const double y = dlyLine.read (d > 2.0 ? d - 1.0 : 1.0);
    double w = x + rp (kDlyFb) * 0.01 * y;
    if (w > 1.0) w = 1.0;                     // the feedback saturates at full scale
    if (w < -1.0) w = -1.0;
    dlyLine.write (w);
    a = b = y;
}

void Srv2000::tickInternal (double x, double& a, double& b)
{
    if ((blockCount++ & (kBlock - 1)) == 0) updateControls();

    // Changing over: fade the reverb out, swap, fade back in
    if (swapPending)
    {
        fade -= fadeStep;
        if (fade <= 0.0)
        {
            fade = 0.0;
            mode = modeIndex (prm[kMode]);
            sel = revSelIndex (prm[kRevSel]);
            roomSim = isOn (prm[kRoomSim]);
            configure();
            setEq();
            setDamping();
            setEarly();
            clearEngine();
            nlShownGate = -1.0;
            if (mode == kModeNonLin) setNlTaps();
            swapPending = false;
        }
    }
    else if (fade < 1.0) { fade += fadeStep; if (fade > 1.0) fade = 1.0; }

    x = eqLow.tick (eqMid.tick (eqHi.tick (x)));
    switch (mode)
    {
        case kModeNonLin: tickNonLin (x, a, b); break;
        case kModeDelay:  tickDelay (x, a, b); break;
        default:          tickReverb (x, a, b); break;
    }
    const int outP = mode == kModeNonLin ? kNlOut : (mode == kModeDelay ? kDlyOut : kRevOut);
    const double g = outS.tick (outputGain (rp (outP))) * fade;
    a = quant16 (a * g);
    b = quant16 (b * g);
}

//==============================================================================
void Srv2000::wetSample (double x, double& wa, double& wb)
{
    // LPF1, pre-emphasis, then the A/D samples at the unit's clock
    hin.write (preEmph.tick (lpfIn.tick (x)));
    acc += ratio;
    while (acc >= 1.0)
    {
        acc -= 1.0;
        const double xs = quant16 (hin.read (1.0 + acc / ratio));
        double a, b;
        tickInternal (xs, a, b);
        oA.write (a); oB.write (b);
    }
    // D/A: back to the host rate, S/H droop, de-emphasis, LPF2 / LPF3, coupling
    wa = hpA.hp (lpfA.tick (deEmA.tick (droopA.tick (oA.read (2.0 - acc)))));
    wb = hpB.hp (lpfB.tick (deEmB.tick (droopB.tick (oB.read (2.0 - acc)))));
}

void Srv2000::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    double dirT, revT;
    const double inT = inputGain (toReal (kInput, tgt[kInput]));
    balanceGains (toReal (kBalance, tgt[kBalance]), dirT, revT);
    const double stT = isOn (tgt[kStereo]) ? 1.0 : 0.0;
    // STEREO: each input's reverb mostly on its own side, some on the other
    const double cross = mode == kModeDelay ? 0.0 : kStereoCross;
    const double norm = 1.0 / std::sqrt (1.0 + cross * cross);
    const double head = std::pow (10.0, -kHeadroomDb / 20.0);
    for (int n = 0; n < numSamples; ++n)
    {
        // INPUT drives only the reverb's converters; their output is brought back by the
        // same amount, so INPUT changes how hard the A/D is hit, not the reverb's level,
        // and the direct sound always passes at unity
        const double gi = gIn.tick (inT);
        const double drive = gi * head, makeup = 1.0 / drive;
        const double l = inL[n], r = inR[n];
        const double m = 0.5 * (l + r);
        double st = stS.tick (stT);
        if (std::fabs (st - stT) < 1e-6) { st = stT; stS.snap (stT); }    // land exactly: MONO is exactly mono

        // MONO: the sum into one unit; STEREO: left into this unit, right into the twin
        const double xl = (m + st * (l - m)) * drive, xr = r * drive;
        double aL, bL, aR = 0.0, bR = 0.0;
        wetSample (xl, aL, bL);
        if (twin) twin->wetSample (xr, aR, bR);
        const double sl = (aL + cross * aR) * norm, sr = (bR + cross * bL) * norm;
        const double wl = aL + st * (sl - aL), wr = aL + st * (sr - aL);
        const double dl = m + st * (l - m), dr = m + st * (r - m);

        const double gd = gDir.tick (dirT), gr = gRev.tick (revT);
        outL[n] = (float) (dl * gd + wl * makeup * gr);
        outR[n] = (float) (dr * gd + wr * makeup * gr);

        // Level LEDs, on the unit's own scale: the higher of what goes into the A/D and
        // the reverb output
        double pk = std::fabs (xl);
        if (st >= 0.5 && std::fabs (xr) > pk) pk = std::fabs (xr);
        if (std::fabs (wl) > pk) pk = std::fabs (wl);
        if (std::fabs (wr) > pk) pk = std::fabs (wr);
        peak = pk > peak ? pk : peak * peakRel;
    }
}

float Srv2000::meterDb() const
{
    return (float) (peak > 1e-7 ? 20.0 * std::log10 (peak) + kNominalDb : -120.0);
}

double Srv2000::hostFilterMagnitude (double f) const
{
    return lpfIn.magnitude (f, fs) * lpfA.magnitude (f, fs) * droopA.magnitude (f, fs);
}

} // namespace tbsrv
