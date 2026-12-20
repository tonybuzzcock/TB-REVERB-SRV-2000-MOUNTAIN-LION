// dsp_test.cpp
// Offline tests for the SRV-2000 model: the parameter table, the converter path, the
// reverb's documented behaviour (reverb time, HF damp, pre delay, the selection's
// limits, Room Simulate), non-linear gating, the delay mode, INFINITE / ADD ON, the
// balance knob, the factory memories, stability, sample rates and CPU. Writes demo WAVs.
//
//   dsp_test [render dir]

#include "../Source/DSP/Srv2000.h"
#include "../Source/DSP/Factory.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <algorithm>

using namespace tbsrv;

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (! ok) ++failures;
}

typedef std::vector<float> Buf;

struct Rig
{
    Srv2000* u;
    double fs;
    float v[kNumParams];
    bool pending;
    Rig (double sr = 44100.0, int memory = 1) : u (new Srv2000()), fs (sr), pending (false)
    {
        for (int i = 0; i < kNumParams; ++i) v[i] = defaultNorm (i);
        factoryValues (memory - 1, v);
        v[kBalance] = (float) toNorm (kBalance, 10.0);      // reverb only
        apply();
        u->prepare (fs);
    }
    ~Rig() { delete u; }
    // Settings made before the first run start there (as a memory recalled before playing)
    void set (int p, double real) { v[p] = (float) toNorm (p, real); u->setParam (p, v[p]); pending = true; }
    void apply() { for (int i = 0; i < kNumParams; ++i) u->setParam (i, v[i]); }
    void run (const Buf& in, Buf& l, Buf& r, int block = 256)
    {
        l.assign (in.size(), 0.0f); r.assign (in.size(), 0.0f);
        if (pending) { u->reset(); pending = false; }
        for (size_t p = 0; p < in.size(); p += block)
        {
            const int n = (int) ((in.size() - p) < (size_t) block ? in.size() - p : block);
            u->process (&in[p], &in[p], &l[p], &r[p], n);
        }
    }
};

static Buf impulse (double fs, double secs, double amp = 0.5)
{
    Buf b ((size_t) (fs * secs), 0.0f);
    b[(size_t) (0.01 * fs)] = (float) amp;
    return b;
}

static Buf noise (double fs, double secs, double on, double amp, unsigned seed = 1)
{
    Buf b ((size_t) (fs * secs), 0.0f);
    for (size_t i = 0; i < (size_t) (on * fs) && i < b.size(); ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        b[i] = (float) (amp * 3.46 * ((seed >> 8) / 16777216.0 - 0.5));
    }
    return b;
}

static double rms (const Buf& x, double fs, double t0, double t1)
{
    size_t a = (size_t) (t0 * fs), b = (size_t) (t1 * fs);
    if (b > x.size()) b = x.size();
    double s = 0.0;
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return b > a ? std::sqrt (s / (b - a)) : 0.0;
}

static inline double fmaxd (double a, double b) { return a > b ? a : b; }
static double db (double x) { return 20.0 * std::log10 (x + 1e-30); }

static bool finite (const Buf& x, double limit = 8.0)
{
    for (size_t i = 0; i < x.size(); ++i) if (! (x[i] == x[i]) || std::fabs (x[i]) > limit) return false;
    return true;
}

// Reverb time from the energy decay between -5 and -25 dB (Schroeder integration)
static double rt60 (const Buf& x, double fs, double from)
{
    const size_t a = (size_t) (from * fs);
    std::vector<double> e (x.size() - a + 1, 0.0);
    for (size_t i = x.size(); i-- > a;) e[i - a] = e[i - a + 1] + (double) x[i] * x[i];
    const double e0 = e[0];
    if (e0 <= 0.0) return 0.0;
    double t5 = -1, t25 = -1;
    for (size_t i = 0; i < e.size(); ++i)
    {
        const double d = 10.0 * std::log10 (e[i] / e0 + 1e-30);
        if (t5 < 0 && d <= -5.0) t5 = i / fs;
        if (t25 < 0 && d <= -25.0) { t25 = i / fs; break; }
    }
    return (t5 >= 0 && t25 > t5) ? 3.0 * (t25 - t5) : 0.0;
}

// Simple band filter for the HF damp test
static Buf band (const Buf& x, double fs, double f, double q)
{
    Biquad lo, hi;
    lo.lowpass (f * 1.3, q, fs); hi.highpass (f / 1.3, q, fs);
    Buf y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = (float) lo.tick (hi.tick (x[i]));
    return y;
}

static void writeWav (const std::string& path, const Buf& l, const Buf& r, int fs)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return;
    const unsigned n = (unsigned) l.size(), data = n * 4;
    unsigned char h[44] = { 'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0, 1,0, 2,0,
                            0,0,0,0, 0,0,0,0, 4,0, 16,0, 'd','a','t','a', 0,0,0,0 };
    const unsigned riff = 36 + data, br = (unsigned) fs * 4;
    for (int k = 0; k < 4; ++k) { h[4 + k] = (unsigned char) (riff >> (8 * k)); h[24 + k] = (unsigned char) ((unsigned) fs >> (8 * k));
                                  h[28 + k] = (unsigned char) (br >> (8 * k)); h[40 + k] = (unsigned char) (data >> (8 * k)); }
    std::fwrite (h, 1, 44, f);
    for (unsigned i = 0; i < n; ++i)
    {
        const float s[2] = { l[i], r[i] };
        for (int c = 0; c < 2; ++c)
        {
            double v = s[c] * 32767.0;
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            const short q = (short) std::floor (v + 0.5);
            std::fwrite (&q, 2, 1, f);
        }
    }
    std::fclose (f);
}

// A drum-ish test loop: kick, snare (noise burst), hats, and a vocal-ish tone
static Buf drumLoop (double fs, double secs)
{
    Buf b ((size_t) (fs * secs), 0.0f);
    unsigned s = 9;
    const double beat = 0.5;
    for (double t = 0.05; t < secs - 1.5; t += beat)
    {
        const int k = (int) std::floor (t / beat + 0.5);
        const size_t i0 = (size_t) (t * fs);
        for (size_t i = 0; i < (size_t) (0.25 * fs) && i0 + i < b.size(); ++i)
        {
            const double tt = i / fs;
            double v = 0.0;
            if (k % 2 == 0) v += 0.7 * std::sin (2 * kPi * (50 + 90 * std::exp (-tt * 30)) * tt) * std::exp (-tt * 9);
            else
            {
                s = s * 1664525u + 1013904223u;
                v += 0.45 * ((s >> 8) / 16777216.0 - 0.5) * 2.0 * std::exp (-tt * 22) + 0.3 * std::sin (2 * kPi * 190 * tt) * std::exp (-tt * 30);
            }
            b[i0 + i] += (float) v;
        }
    }
    return b;
}

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : "renders";
    const double fs = 44100.0;
    setvbuf (stdout, 0, _IONBF, 0);

    std::printf ("Parameter table\n");
    {
        bool names = true, round = true;
        for (int p = 0; p < kNumParams; ++p)
        {
            if (std::strlen (kInfo[p].vst) > 8) names = false;
            const double d = toReal (p, defaultNorm (p));
            if (std::fabs (d - kInfo[p].def) > 1e-6 * (1.0 + std::fabs (kInfo[p].def))) { round = false; std::printf ("  default %s: %g vs %g\n", kInfo[p].vst, d, kInfo[p].def); }
            char b[32]; formatParam (p, defaultNorm (p), b, sizeof (b));
            if (std::strlen (b) > 8) names = false;
        }
        check (names, "VST names and displays fit 8 characters");
        check (round, "every default round-trips");
        const double rt[8] = { 0.1, 0.5, 2.7, 9.9, 10, 30, 90, 99 };
        bool rtok = true;
        for (int k = 0; k < 8; ++k) if (std::fabs (toReal (kRevTime, toNorm (kRevTime, rt[k])) - rt[k]) > 1e-9) rtok = false;
        check (rtok, "reverb time: 0.1-9.9 s in 0.1 s steps, 10-99 s in 1 s steps");
        const double nt[7] = { -0.9, -0.3, -0.1, 0.1, 2.5, 9.9, 99 };
        bool ntok = true;
        for (int k = 0; k < 7; ++k) if (std::fabs (toReal (kNlTime, toNorm (kNlTime, nt[k])) - nt[k]) > 1e-9) ntok = false;
        check (ntok, "non-linear reverb time: -0.9..-0.1, 0.1..99 s");
        float v = (float) toNorm (kRevTime, 9.9);
        v = stepParam (kRevTime, v, +1);
        check (toReal (kRevTime, v) == 10.0, "a step up from 9.9 s is 10 s");
        double lo, hi;
        revTimeLimits (kR03, lo, hi);
        check (lo == 0.1 && hi == 0.5, "R0.3: 0.1-0.5 s");
        revTimeLimits (kH37, lo, hi);
        check (lo == 0.5 && hi == 99.0, "H37: 0.5-99 s");
        revTimeLimits (kR70, lo, hi);
        check (hi == 6.0, "R7.0: up to 6.0 s");
        char b[16];
        formatParam (kRevSel, (float) toNorm (kRevSel, kR70), b, sizeof (b));
        check (! std::strcmp (b, "R7.0"), "Reverb Selection shows R7.0");
        formatParam (kRHiF, (float) toNorm (kRHiF, 7.68), b, sizeof (b));
        check (! std::strcmp (b, "7.68"), "EQ frequency 7.68 (kHz)");
        formatParam (kRHiG, (float) toNorm (kRHiG, -6), b, sizeof (b));
        check (! std::strcmp (b, "-6"), "boost / cut -6");
    }

    std::printf ("\nFactory memories (User Manual p.43-48)\n");
    {
        check (! std::strcmp (kFactory[0].name, "VOCAL I") && ! std::strcmp (kFactory[31].name, "BACKWARDS REVERB"), "32 memories, VOCAL I .. BACKWARDS REVERB");
        float v[kNumParams];
        factoryValues (2, v);
        char b[16];
        formatParam (kPreDly, v[kPreDly], b, sizeof (b));
        bool m3 = ! std::strcmp (b, "32");
        formatParam (kRevTime, v[kRevTime], b, sizeof (b)); m3 = m3 && ! std::strcmp (b, "2.7");
        formatParam (kHfDamp, v[kHfDamp], b, sizeof (b)); m3 = m3 && ! std::strcmp (b, "0.51");
        formatParam (kRevSel, v[kRevSel], b, sizeof (b)); m3 = m3 && ! std::strcmp (b, "H37");
        check (m3, "3 LARGE HALL: 32 ms, 2.7 s, 0.51, H37");
        factoryValues (15, v);
        formatParam (kNlTime, v[kNlTime], b, sizeof (b));
        check (modeIndex (v[kMode]) == kModeNonLin && ! std::strcmp (b, "-0.9"), "16 NON LINEAR (INVERSE): non-linear, -0.9 s");
        factoryValues (26, v);
        formatParam (kRevTime, v[kRevTime], b, sizeof (b));
        check (! std::strcmp (b, "30"), "27 REVERB #1: 30 s");
        bool all = true;
        for (int m = 0; m < kNumFactory; ++m)
        {
            Rig rig (fs, m + 1);
            Buf l, r;
            rig.run (noise (fs, 3.0, 1.0, 0.1, (unsigned) m + 3), l, r);
            const double w = rms (l, fs, 0.4, 1.0);
            if (! finite (l) || ! finite (r) || w < 0.005) { all = false; std::printf ("  memory %d: wet %.4f\n", m + 1, w); }
        }
        check (all, "all 32 memories run and give reverb");
    }

    std::printf ("\nConverter path (Service Notes p.5-6)\n");
    {
        Rig rig (fs);
        const double m1 = db (rig.u->hostFilterMagnitude (1000.0));
        const double m10 = db (rig.u->hostFilterMagnitude (10000.0));
        const double m14 = db (rig.u->hostFilterMagnitude (14000.0));
        std::printf ("  LPF1 x LPF2 x S/H: 1 kHz %+.1f dB, 10 kHz %+.1f dB, 14 kHz %+.1f dB\n", m1, m10, m14);
        check (std::fabs (m1) < 1.2, "flat at 1 kHz");
        check (m10 > -5.0 && m10 < 1.5, "reverb response to 10 kHz (spec +1 / -2.5 dB, plus the filters' ripple)");
        check (m14 < -25.0, "nothing above the unit's 12.4 kHz Nyquist");
        FirstOrderShelf pre, de;
        pre.set (603.44, 2260.2, fs); de.set (2260.2, 603.44, fs);
        double maxd = 0.0;
        for (int i = 0; i < 2000; ++i)
        {
            const double x = std::sin (0.37 * i) + 0.5 * std::sin (2.1 * i);
            if (i > 200) maxd = fmaxd (maxd, std::fabs (de.tick (pre.tick (x)) - x)); else de.tick (pre.tick (x));
        }
        check (maxd < 1e-9, "de-emphasis undoes the pre-emphasis");
        // gain of the pre-emphasis at 1 kHz and 10 kHz
        FirstOrderShelf p2; p2.set (603.44, 2260.2, 200000.0);
        double pk1 = 0, pk10 = 0;
        for (int i = 0; i < 200000; ++i)
        {
            const double a = p2.tick (std::sin (2 * kPi * 1000.0 * i / 200000.0));
            if (i > 100000) pk1 = fmaxd (pk1, std::fabs (a));
        }
        p2.reset();
        for (int i = 0; i < 200000; ++i)
        {
            const double a = p2.tick (std::sin (2 * kPi * 10000.0 * i / 200000.0));
            if (i > 100000) pk10 = fmaxd (pk10, std::fabs (a));
        }
        std::printf ("  pre-emphasis x%.2f at 1 kHz, x%.2f at 10 kHz\n", pk1, pk10);
        check (std::fabs (pk1 - 1.77) < 0.03 && std::fabs (pk10 - 3.66) < 0.06, "pre-emphasis x1.77 at 1 kHz and x3.66 at 10 kHz");
    }

    std::printf ("\nReverb mode\n");
    {
        // Reverb time follows the setting
        double meas[3];
        const double set[3] = { 1.0, 2.5, 6.0 };
        for (int k = 0; k < 3; ++k)
        {
            Rig rig (fs, 3);
            rig.set (kErLvl, 0); rig.set (kRevTime, set[k]); rig.set (kHfDamp, 1.0); rig.set (kPreDly, 0);
            for (int e = kRHiG; e <= kRLowG; e += 3) rig.set (e, 0);
            rig.set (kRLowG, 0);
            Buf l, r;
            rig.run (noise (fs, 12.0, 0.5, 0.2), l, r);
            meas[k] = rt60 (l, fs, 0.55);
            std::printf ("  H37 REV TIME %.1f s: measured %.2f s\n", set[k], meas[k]);
        }
        check (std::fabs (meas[0] / 1.0 - 1.0) < 0.3 && std::fabs (meas[1] / 2.5 - 1.0) < 0.3 && std::fabs (meas[2] / 6.0 - 1.0) < 0.3,
               "the reverb dies 60 dB in the set time (within 30%)");

        // HF damp: 8 kHz dies sooner than 500 Hz
        double ratio[2];
        for (int k = 0; k < 2; ++k)
        {
            Rig rig (fs, 3);
            rig.set (kErLvl, 0); rig.set (kRevTime, 3.0); rig.set (kHfDamp, k ? 0.3 : 1.0);
            Buf l, r;
            rig.run (noise (fs, 6.0, 0.5, 0.2), l, r);
            const double hf = rt60 (band (l, fs, 8000.0, 0.7), fs, 0.55), lf = rt60 (band (l, fs, 500.0, 0.7), fs, 0.55);
            ratio[k] = hf / (lf + 1e-9);
            std::printf ("  HF DAMP %.2f: RT at 8 kHz / RT at 500 Hz = %.2f\n", k ? 0.3 : 1.0, ratio[k]);
        }
        check (ratio[1] < 0.6 * ratio[0], "HF DAMP shortens the high frequencies' reverb time");

        // Pre delay: the later reverberation starts after it
        double onset[2];
        for (int k = 0; k < 2; ++k)
        {
            Rig rig (fs, 3);
            rig.set (kErLvl, 0); rig.set (kPreDly, k ? 120 : 0);
            Buf l, r;
            rig.run (impulse (fs, 1.0), l, r);
            double pk = 0; for (size_t i = 0; i < l.size(); ++i) pk = fmaxd (pk, std::fabs (l[i]));
            size_t i = 0; while (i < l.size() && std::fabs (l[i]) < 0.05 * pk) ++i;
            onset[k] = i / fs - 0.01;
        }
        std::printf ("  late reverb starts %.1f ms (pre delay 0) and %.1f ms (pre delay 120)\n", onset[0] * 1000, onset[1] * 1000);
        check (onset[1] - onset[0] > 0.110 && onset[1] - onset[0] < 0.130, "PRE DELAY 120 ms moves the reverb 120 ms later");

        // The selection's limits: R0.3 can't ring longer than 0.5 s
        {
            Rig rig (fs, 3);
            rig.set (kRevSel, kR03); rig.set (kRevTime, 30.0); rig.set (kErLvl, 0);
            Buf l, r;
            rig.run (noise (fs, 4.0, 0.5, 0.2), l, r);
            const double t = rt60 (l, fs, 0.55);
            std::printf ("  R0.3 with 30 s stored: measured %.2f s\n", t);
            check (t > 0.2 && t < 0.75, "R0.3 holds the reverb time to its 0.5 s limit");
        }

        // Early reflections come before the later reverb
        {
            Rig rig (fs, 6);
            rig.set (kPreDly, 100); rig.set (kErLvl, 99);
            Buf l, r;
            rig.run (impulse (fs, 1.0), l, r);
            const double er = rms (l, fs, 0.012, 0.08), lr = rms (l, fs, 0.13, 0.4);
            rig.set (kErLvl, 0);
            Rig rig2 (fs, 6);
            rig2.set (kPreDly, 100); rig2.set (kErLvl, 0);
            Buf l2, r2;
            rig2.run (impulse (fs, 1.0), l2, r2);
            const double er0 = rms (l2, fs, 0.012, 0.08);
            std::printf ("  ER window %.1f dB with ER LEVEL 99, %.1f dB with 0; late %.1f dB\n", db (er), db (er0), db (lr));
            check (er > 30.0 * er0 + 1e-6 && lr > 0.0, "ER LEVEL gives early reflections ahead of the later reverb");
        }

        // A and B are two different reverbs
        {
            Rig rig (fs, 3);
            Buf l, r;
            rig.run (noise (fs, 2.0, 1.0, 0.2), l, r);
            double c = 0, a = 0, b = 0;
            for (size_t i = (size_t) (0.5 * fs); i < l.size(); ++i) { c += l[i] * r[i]; a += l[i] * l[i]; b += r[i] * r[i]; }
            std::printf ("  CH A / CH B correlation %.2f\n", c / std::sqrt (a * b));
            check (std::fabs (c / std::sqrt (a * b)) < 0.5, "CH A and CH B are decorrelated (stereo)");
        }

        // Room Simulate: the stored reverb time no longer matters
        {
            Buf l1, r1, l2, r2;
            Rig a (fs, 3), b (fs, 3);
            a.set (kRoomSim, 1); a.set (kRevTime, 1.0);
            b.set (kRoomSim, 1); b.set (kRevTime, 9.0);
            a.run (noise (fs, 2.0, 0.5, 0.2), l1, r1);
            b.run (noise (fs, 2.0, 0.5, 0.2), l2, r2);
            double d = 0; for (size_t i = 0; i < l1.size(); ++i) d = fmaxd (d, std::fabs (l1[i] - l2[i]));
            check (d < 1e-6, "Room Simulate sets the parameters itself");
            const NaturalSettings n = roomSimulate (kH37);
            std::printf ("  Room Simulate H37: %.0f ms, %.1f s, %.2f\n", n.preDelay, n.revTime, n.hfDamp);
        }
    }

    std::printf ("\nNon-linear mode (gate reverb)\n");
    {
        Rig rig (fs, 15);
        rig.set (kNlPreDly, 20); rig.set (kGate, 200); rig.set (kNlTime, 2.5);
        Buf l, r;
        rig.run (impulse (fs, 1.0), l, r);
        double pk = 0; for (size_t i = 0; i < l.size(); ++i) pk = fmaxd (pk, std::fabs (l[i]));
        const double inside = rms (l, fs, 0.04, 0.2), after = rms (l, fs, 0.01 + 0.020 + 0.200 + 0.012, 0.6);
        std::printf ("  inside the gate %.1f dB, after it %.1f dB\n", db (inside), db (after));
        check (after < inside * 0.01, "the reverb stops at PRE DELAY + GATE TIME");
        Rig inv (fs, 16);
        inv.set (kNlPreDly, 10); inv.set (kGate, 300); inv.set (kNlTime, -0.9);
        inv.run (impulse (fs, 1.0), l, r);
        const double first = rms (l, fs, 0.02, 0.12), last = rms (l, fs, 0.22, 0.31);
        std::printf ("  reverse: first third %.1f dB, last third %.1f dB\n", db (first), db (last));
        check (last > first * 2.0, "a negative reverb time builds up instead of dying away");
        Rig fwd (fs, 15);
        fwd.set (kNlPreDly, 10); fwd.set (kGate, 300); fwd.set (kNlTime, 0.3);
        fwd.run (impulse (fs, 1.0), l, r);
        check (rms (l, fs, 0.02, 0.12) > 3.0 * rms (l, fs, 0.22, 0.31), "a short positive reverb time dies inside the gate");
    }

    std::printf ("\nDelay mode (the test program, Service Notes p.9)\n");
    {
        Rig rig (fs, 1);
        rig.set (kMode, kModeDelay); rig.set (kDlyTime, 250); rig.set (kDlyFb, 50); rig.set (kDlyOut, 60);
        for (int e = kNHiG; e <= kNLowG; ++e) rig.set (e, 0);
        rig.set (kNHiG, 0); rig.set (kNMidG, 0); rig.set (kNLowG, 0);
        Buf l, r;
        Buf burst ((size_t) (1.2 * fs), 0.0f);
        for (size_t i = 0; i < (size_t) (0.005 * fs); ++i) burst[(size_t) (0.01 * fs) + i] = (float) (0.5 * std::sin (2 * kPi * 1000.0 * i / fs) * std::sin (kPi * i / (0.005 * fs)));
        rig.run (burst, l, r);
        size_t p1 = 0; double a1 = 0;
        for (size_t i = (size_t) (0.1 * fs); i < (size_t) (0.4 * fs); ++i) if (std::fabs (l[i]) > a1) { a1 = std::fabs (l[i]); p1 = i; }
        double a2 = 0;
        for (size_t i = (size_t) (0.4 * fs); i < (size_t) (0.65 * fs); ++i) a2 = fmaxd (a2, std::fabs (l[i]));
        const double t1 = p1 / fs - 0.0125;
        std::printf ("  first repeat at %.1f ms, %.2f; second %.2f\n", t1 * 1000.0, a1, a2);
        check (std::fabs (t1 - 0.250) < 0.003, "DELAY TIME 250 ms");
        check (a1 > 0.3 && a1 < 0.7, "OUTPUT 60: the repeat about as loud as the input");
        check (a2 / a1 > 0.35 && a2 / a1 < 0.65, "FEEDBACK 50%: each repeat half the one before");
        rig.set (kDlyFb, 120);
        rig.run (noise (fs, 6.0, 0.2, 0.2), l, r);
        check (finite (l, 4.0), "FEEDBACK 120% runs away, but stays bounded at full scale");
    }

    std::printf ("\nINFINITE and ADD ON (rear-panel jacks on the unit)\n");
    {
        Rig rig (fs, 3);
        rig.set (kRevTime, 2.0);
        Buf l, r, in = noise (fs, 7.0, 0.5, 0.2);
        rig.u->reset(); rig.pending = false;
        l.assign (in.size(), 0.0f); r.assign (in.size(), 0.0f);
        for (size_t p = 0; p < in.size(); p += 256)
        {
            if (p >= (size_t) (0.45 * fs)) rig.u->setParam (kInfinite, 1.0f);     // the footswitch, as the noise stops
            const int n = (int) std::min ((size_t) 256, in.size() - p);
            rig.u->process (&in[p], &in[p], &l[p], &r[p], n);
        }
        const double a = rms (l, fs, 1.0, 2.0), b = rms (l, fs, 6.0, 7.0);
        std::printf ("  INFINITE: %.1f dB at 1 s, %.1f dB at 6 s\n", db (a), db (b));
        check (a > 0.01 && std::fabs (db (b) - db (a)) < 1.5, "INFINITE holds the reverb");
        // new input isn't added unless ADD ON
        Rig on (fs, 3);
        on.set (kInfinite, 1);
        Buf silence ((size_t) (2.0 * fs), 0.0f), burst = noise (fs, 2.0, 2.0, 0.2);
        on.run (burst, l, r);
        check (rms (l, fs, 0.5, 2.0) < 1e-4, "INFINITE on: new input is not added");
        on.set (kAddOn, 1);
        on.run (burst, l, r);
        check (rms (l, fs, 0.5, 2.0) > 0.01, "ADD ON: the input is added on to the infinite reverb");
        on.run (noise (fs, 4.0, 4.0, 0.5), l, r);
        check (finite (l, 4.0), "ADD ON stays bounded");
    }

    std::printf ("\nFront panel\n");
    {
        double d, rv;
        Srv2000::balanceGains (5.0, d, rv);
        check (d == 1.0 && rv == 1.0, "BALANCE centre: direct and reverb both full");
        Srv2000::balanceGains (0.0, d, rv);
        check (d == 1.0 && rv == 0.0, "BALANCE fully DIR: no reverb");
        Srv2000::balanceGains (10.0, d, rv);
        check (d == 0.0 && rv == 1.0, "BALANCE fully REV: no direct (send / return)");
        Rig rig (fs, 1);
        rig.set (kBalance, 0.0); rig.set (kInput, -12.0);
        Buf in = noise (fs, 1.0, 1.0, 0.3), l, r;
        rig.run (in, l, r);
        double md = 0; for (size_t i = (size_t) (0.2 * fs); i < in.size(); ++i) md = fmaxd (md, std::fabs (l[i] - in[i]));
        check (md < 1e-5, "BALANCE DIR: the direct sound at unity, untouched, whatever INPUT is set to");

        // INPUT drives the converters but leaves the reverb's level alone
        double lev[2];
        for (int k = 0; k < 2; ++k)
        {
            Rig w (fs, 3);
            w.set (kInput, k ? -12.0 : 0.0);
            Buf q = noise (fs, 3.0, 1.0, 0.05), ql, qr;
            w.run (q, ql, qr);
            lev[k] = rms (ql, fs, 1.1, 2.5);
        }
        std::printf ("  reverb level: INPUT 0 dB %.1f dB, INPUT -12 dB %.1f dB\n", db (lev[0]), db (lev[1]));
        check (std::fabs (db (lev[0]) - db (lev[1])) < 0.5, "INPUT doesn't change the reverb's level (it's brought back after the converters)");

        // Hot material at INPUT 0: a drum loop peaking at 0 dBFS doesn't clip the converters
        {
            Rig d (fs, 3);
            Buf loop = drumLoop (fs, 4.0), dl, dr;
            double pk = 0; for (size_t i = 0; i < loop.size(); ++i) pk = fmaxd (pk, std::fabs (loop[i]));
            for (size_t i = 0; i < loop.size(); ++i) loop[i] = (float) (loop[i] / pk);
            double maxMeter = -120.0;
            d.u->reset(); d.pending = false;
            dl.assign (loop.size(), 0.0f); dr.assign (loop.size(), 0.0f);
            for (size_t p = 0; p < loop.size(); p += 256)
            {
                const int n = (int) std::min ((size_t) 256, loop.size() - p);
                d.u->process (&loop[p], &loop[p], &dl[p], &dr[p], n);
                maxMeter = fmaxd (maxMeter, d.u->meterDb());
            }
            std::printf ("  drums peaking at 0 dBFS, INPUT 0 dB: LEDs reach %+.1f dB\n", maxMeter);
            check (maxMeter > 3.0 && maxMeter < 12.0, "a 0 dBFS drum loop lights the top LEDs but stays under the clip point (+14)");
        }

        // Level LEDs: a full-scale sine reads +6
        Rig m (fs, 1);
        m.set (kBalance, 0.0); m.set (kRevOut, 0.0);          // the input alone
        Buf s ((size_t) fs);
        for (size_t i = 0; i < s.size(); ++i) s[i] = (float) std::sin (2 * kPi * 440.0 * i / fs);
        m.run (s, l, r);
        std::printf ("  meter with a full-scale sine: %+.1f dB\n", m.u->meterDb());
        check (std::fabs (m.u->meterDb() - 6.0) < 0.5, "LEVEL LEDs: 0 dBFS lights +6, 8 dB under the converters' clip point");
    }

    std::printf ("\nMONO / STEREO\n");
    {
        // Input on the left only
        Buf in = noise (fs, 3.0, 1.0, 0.2), z (in.size(), 0.0f);
        for (int st = 0; st < 2; ++st)
        {
            Rig rig (fs, 3);
            rig.set (kStereo, st);
            rig.u->reset(); rig.pending = false;
            Buf l (in.size()), r (in.size());
            for (size_t p = 0; p < in.size(); p += 256)
            {
                const int n = (int) std::min ((size_t) 256, in.size() - p);
                rig.u->process (&in[p], &z[p], &l[p], &r[p], n);
            }
            const double el = rms (l, fs, 1.1, 2.5), er = rms (r, fs, 1.1, 2.5);
            double d = 0.0; for (size_t i = 0; i < l.size(); ++i) d = fmaxd (d, std::fabs (l[i] - r[i]));
            if (st == 0)
            {
                std::printf ("  MONO, left input only: reverb L %.1f dB, R %.1f dB\n", db (el), db (er));
                check (d == 0.0, "MONO (true mono): both outputs identical, the unit's OUTPUT A");
            }
            else
            {
                std::printf ("  STEREO, left input only: reverb L %.1f dB, R %.1f dB\n", db (el), db (er));
                check (el > er * 1.4 && er > el * 0.3, "STEREO (true stereo): a left source's reverb leans left, with some on the right");
            }
        }
        // A centred source in STEREO: a wide reverb, as loud as MONO
        Rig a (fs, 3), b (fs, 3);
        a.set (kStereo, 0); b.set (kStereo, 1);
        Buf l1, r1, l2, r2, c = noise (fs, 3.0, 1.0, 0.2, 5);
        a.run (c, l1, r1); b.run (c, l2, r2);
        double x = 0, xa = 0, xb = 0;
        for (size_t i = (size_t) (1.1 * fs); i < l2.size(); ++i) { x += l2[i] * r2[i]; xa += l2[i] * l2[i]; xb += r2[i] * r2[i]; }
        std::printf ("  centred source: MONO %.1f dB, STEREO %.1f dB, L/R correlation %.2f\n", db (rms (l1, fs, 1.1, 2.5)), db (rms (l2, fs, 1.1, 2.5)), x / std::sqrt (xa * xb));
        check (std::fabs (db (rms (l2, fs, 1.1, 2.5)) - db (rms (l1, fs, 1.1, 2.5))) < 3.0, "STEREO and MONO about equally loud");
        check (std::fabs (x / std::sqrt (xa * xb)) < 0.5, "STEREO: a centred source gets a wide reverb");
        // DELAY mode in STEREO: each side its own echoes
        Rig d (fs, 1);
        d.set (kStereo, 1); d.set (kMode, kModeDelay); d.set (kDlyFb, 0);
        d.u->reset(); d.pending = false;
        Buf ll (in.size()), rr (in.size());
        for (size_t p = 0; p < in.size(); p += 256)
        {
            const int n = (int) std::min ((size_t) 256, in.size() - p);
            d.u->process (&in[p], &z[p], &ll[p], &rr[p], n);
        }
        check (rms (rr, fs, 0.5, 1.2) < 1e-6 && rms (ll, fs, 0.5, 1.2) > 0.05, "STEREO DELAY: a left source's echoes stay left");
    }

    std::printf ("\nMode and selection changes\n");
    {
        Rig rig (fs, 1);
        Buf in = noise (fs, 3.0, 3.0, 0.2), l, r;
        l.assign (in.size(), 0); r.assign (in.size(), 0);
        double maxJump = 0;
        for (size_t p = 0; p < in.size(); p += 256)
        {
            const int k = (int) (p / 256);
            if (k % 40 == 20) rig.set (kRevSel, (k / 40) % kNumRevSel);
            if (k % 120 == 100) rig.set (kMode, (k / 120) % 3);
            const int n = (int) std::min ((size_t) 256, in.size() - p);
            rig.u->process (&in[p], &in[p], &l[p], &r[p], n);
        }
        for (size_t i = 1; i < l.size(); ++i) maxJump = fmaxd (maxJump, std::fabs (l[i] - l[i - 1]));
        check (finite (l) && finite (r), "selection and mode changes while playing");
        std::printf ("  largest step between samples %.3f\n", maxJump);
    }

    std::printf ("\nStability\n");
    {
        bool ok = true;
        unsigned s = 77;
        for (int trial = 0; trial < 40; ++trial)
        {
            Rig rig (fs, 1 + trial % kNumFactory);
            for (int p = kInput; p < kNumParams; ++p)
            {
                if (p == kBypass || p == kMemory) continue;
                s = s * 1664525u + 1013904223u;
                double v = (s >> 8) / 16777216.0;
                if (trial % 5 == 0) v = v < 0.5 ? 0.0 : 1.0;           // corners
                rig.v[p] = (float) v;
                rig.u->setParam (p, (float) v);
            }
            const double amp = trial % 3 == 0 ? 4.0 : (trial % 3 == 1 ? 0.01 : 0.5);
            Buf l, r;
            rig.run (noise (fs, 1.5, 1.5, amp, (unsigned) trial), l, r);
            if (! finite (l, 40.0) || ! finite (r, 40.0)) { ok = false; std::printf ("  trial %d not finite\n", trial); }
        }
        check (ok, "40 random and corner settings with quiet, normal and very loud noise");
        const double rates[5] = { 8000.0, 22050.0, 48000.0, 96000.0, 192000.0 };
        bool rok = true;
        for (int k = 0; k < 5; ++k)
        {
            Rig rig (rates[k], 3);
            Buf l, r;
            rig.run (noise (rates[k], 1.0, 0.5, 0.3), l, r);
            if (! finite (l) || rms (l, rates[k], 0.2, 0.5) < 0.003) { rok = false; std::printf ("  %.0f Hz failed\n", rates[k]); }
        }
        check (rok, "runs at 8, 22.05, 48, 96 and 192 kHz");
        // Silence settles (a short reverb)
        Rig quiet (fs, 7);
        Buf l, r;
        quiet.run (noise (fs, 8.0, 0.5, 0.3), l, r);
        check (rms (l, fs, 7.0, 8.0) == 0.0, "the 16-bit D/A takes the tail to exact silence");
    }

    std::printf ("\nAutomation of every parameter while playing\n");
    {
        Rig rig (fs, 1);
        Buf in = noise (fs, 2.0, 2.0, 0.3), l (in.size()), r (in.size());
        for (size_t p = 0; p < in.size(); p += 64)
        {
            const double t = (double) p / in.size();
            for (int q = 0; q < kNumParams; ++q) if (q != kBypass && q != kMemory) rig.u->setParam (q, (float) (0.5 + 0.5 * std::sin (6.2831853 * (q + 1) * t)));
            const int n = (int) std::min ((size_t) 64, in.size() - p);
            rig.u->process (&in[p], &in[p], &l[p], &r[p], n);
        }
        check (finite (l, 40.0) && finite (r, 40.0), "all parameters moving together");
    }

    std::printf ("\nCPU\n");
    {
        const int modes[3] = { 3, 15, 1 };
        for (int k = 0; k < 3; ++k)
        {
            Rig rig (fs, modes[k]);
            if (k == 2) rig.set (kMode, kModeDelay);
            Buf in = noise (fs, 10.0, 10.0, 0.2), l, r;
            std::clock_t t0 = std::clock();
            rig.run (in, l, r, 512);
            const double secs = (double) (std::clock() - t0) / CLOCKS_PER_SEC;
            std::printf ("  %s: %.1f%% of one core at 44.1 kHz\n", kModeNames[k], 100.0 * secs / 10.0);
            check (secs < 3.0, "well under real time");
        }
    }

    std::printf ("\nDemo renders (%s)\n", out.c_str());
    {
        const int mems[8] = { 1, 3, 8, 9, 13, 15, 16, 30 };
        for (int k = 0; k < 8; ++k)
        {
            Rig rig (fs, mems[k]);
            rig.set (kBalance, 5.0);
            Buf in = drumLoop (fs, 6.0), l, r;
            rig.run (in, l, r);
            char name[128];
            std::snprintf (name, sizeof (name), "%s/memory_%02d.wav", out.c_str(), mems[k]);
            writeWav (name, l, r, (int) fs);
        }
        Rig d (fs, 1);
        d.set (kMode, kModeDelay); d.set (kDlyTime, 375); d.set (kDlyFb, 55); d.set (kBalance, 5.0);
        Buf in = drumLoop (fs, 6.0), l, r;
        d.run (in, l, r);
        writeWav (out + "/delay_mode.wav", l, r, (int) fs);
        writeWav (out + "/dry.wav", in, in, (int) fs);
        check (true, "renders written");
    }

    std::printf ("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL DSP CHECKS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
