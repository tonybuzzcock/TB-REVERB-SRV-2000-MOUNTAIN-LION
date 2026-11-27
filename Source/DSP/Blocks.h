// Blocks.h
// Building blocks for the SRV-2000 model: delay lines with cubic interpolation, RBJ
// biquads, one-pole filters, a Chebyshev low-pass (the hybrid 10.25 kHz anti-alias
// filters LPF1-3), the first-order pre- / de-emphasis pair, allpass diffusers and
// smoothers.
//
// Plain C++98. Buffers are allocated in prepare(), never while processing.

#ifndef TBSRV_BLOCKS_H
#define TBSRV_BLOCKS_H

#include <cmath>
#include <vector>

namespace tbsrv
{

const double kPi = 3.14159265358979323846;
const double kTwoPi = 2.0 * kPi;

inline double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

//==============================================================================
// Delay line: power-of-two ring, read at a fractional delay in samples.
class DelayLine
{
public:
    DelayLine() : mask (0), pos (0) {}

    void allocate (int maxSamples)
    {
        int n = 16;
        while (n < maxSamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        pos = 0;
    }
    void clear() { for (size_t i = 0; i < buf.size(); ++i) buf[i] = 0.0f; }
    int  capacity() const { return mask - 4; }

    inline void write (double x) { buf[(size_t) pos] = (float) x; pos = (pos + 1) & mask; }

    // Delay of d samples, read after this sample's write(): reads start at d = 1
    inline double read (double d) const
    {
        if (d < 1.0) d = 1.0;
        if (d > mask - 4) d = mask - 4;
        const int di = (int) d;
        const double f = d - di;
        const int i0 = (pos - 1 - di) & mask;
        const double y0 = buf[(size_t) ((i0 + 1) & mask)];
        const double y1 = buf[(size_t) i0];
        const double y2 = buf[(size_t) ((i0 - 1) & mask)];
        const double y3 = buf[(size_t) ((i0 - 2) & mask)];
        const double c1 = 0.5 * (y2 - y0);
        const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
        const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    // Whole-sample read: d = 0 is the sample just written
    inline double tap (int d) const { return buf[(size_t) ((pos - 1 - d) & mask)]; }

private:
    std::vector<float> buf;
    int mask, pos;
};

//==============================================================================
// One-pole smoother
struct Smooth
{
    double y, k;
    Smooth() : y (0.0), k (1.0) {}
    void setTime (double seconds, double fs) { k = 1.0 - std::exp (-1.0 / (seconds * fs)); }
    inline double tick (double target) { y += (target - y) * k; return y; }
    void snap (double v) { y = v; }
};

//==============================================================================
// Biquad, transposed direct form II, RBJ cookbook designs
struct Biquad
{
    double b0, b1, b2, a1, a2, z1, z2;
    Biquad() : b0 (1), b1 (0), b2 (0), a1 (0), a2 (0), z1 (0), z2 (0) {}
    void reset() { z1 = z2 = 0.0; }
    void copyCoefs (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    inline double tick (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    static double safeF (double f, double fs) { return clampd (f, 5.0, 0.45 * fs); }

    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }
    void lowpass (double f, double q, double fs)
    {
        const double w = kTwoPi * safeF (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double f, double q, double fs)
    {
        const double w = kTwoPi * safeF (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak (double f, double q, double dB, double fs)
    {
        const double A = std::pow (10.0, dB / 40.0);
        const double w = kTwoPi * safeF (f, fs) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (double f, double dB, double fs)
    {
        const double A = std::pow (10.0, dB / 40.0);
        const double w = kTwoPi * safeF (f, fs) / fs, c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt (2.0);
        const double sa = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
             (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void highShelf (double f, double dB, double fs)
    {
        const double A = std::pow (10.0, dB / 40.0);
        const double w = kTwoPi * safeF (f, fs) / fs, c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt (2.0);
        const double sa = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
             (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
    // Magnitude at f (tests and the README)
    double magnitude (double f, double fs) const
    {
        const double w = kTwoPi * f / fs;
        const double cr = std::cos (w), ci = -std::sin (w), c2r = std::cos (2 * w), c2i = -std::sin (2 * w);
        const double nr = b0 + b1 * cr + b2 * c2r, ni = b1 * ci + b2 * c2i;
        const double dr = 1.0 + a1 * cr + a2 * c2r, di = a1 * ci + a2 * c2i;
        return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
    }
};

// One-pole low-pass / high-pass
struct OnePole
{
    double a, z;
    OnePole() : a (1.0), z (0.0) {}
    void reset() { z = 0.0; }
    void setLowpass (double f, double fs) { a = 1.0 - std::exp (-kTwoPi * clampd (f, 1.0, 0.49 * fs) / fs); }
    inline double lp (double x) { z += a * (x - z); return z; }
    inline double hp (double x) { z += a * (x - z); return x - z; }
};

//==============================================================================
// First-order shelf (1 + s/wz) / (1 + s/wp) by the bilinear transform with prewarping.
// Pre-emphasis: zero 603 Hz, pole 2260 Hz gives the service notes' x1.77 at 1 kHz and
// x3.66 at 10 kHz. De-emphasis is the same with zero and pole swapped.
struct FirstOrderShelf
{
    double b0, b1, a1, z;
    FirstOrderShelf() : b0 (1), b1 (0), a1 (0), z (0) {}
    void reset() { z = 0.0; }
    void set (double fz, double fp, double fs)
    {
        const double K = 2.0 * fs;
        const double wz = 2.0 * fs * std::tan (kPi * clampd (fz, 1.0, 0.45 * fs) / fs);
        const double wp = 2.0 * fs * std::tan (kPi * clampd (fp, 1.0, 0.45 * fs) / fs);
        // H(s) = (1 + s/wz) / (1 + s/wp), s = K (1 - z^-1) / (1 + z^-1)
        const double n0 = 1.0 + K / wz, n1 = 1.0 - K / wz;
        const double d0 = 1.0 + K / wp, d1 = 1.0 - K / wp;
        b0 = n0 / d0; b1 = n1 / d0; a1 = d1 / d0;
    }
    inline double tick (double x)
    {
        const double y = b0 * x + z;
        z = b1 * x - a1 * y;
        return y;
    }
};

//==============================================================================
// Chebyshev type I low-pass, 8th order (four biquads), 0.5 dB ripple, unity at DC:
// stands in for the AFL89WB10250 hybrid anti-alias / reconstruction filters (cut-off
// 10.25 kHz, Service Notes p.5-6). Their real response isn't published.
class ChebyLowpass
{
public:
    enum { kSections = 4 };

    void set (double fc, double fs, double rippleDb = 0.5)
    {
        const int N = 2 * kSections;
        fc = clampd (fc, 20.0, 0.45 * fs);
        const double eps = std::sqrt (std::pow (10.0, rippleDb / 10.0) - 1.0);
        const double v0 = asinhd (1.0 / eps) / N;
        const double K = 2.0 * fs;
        const double wc = K * std::tan (kPi * fc / fs);
        for (int k = 0; k < kSections; ++k)
        {
            const double th = kPi * (2.0 * (k + 1) - 1.0) / (2.0 * N);
            const double re = -std::sinh (v0) * std::sin (th) * wc;
            const double im =  std::cosh (v0) * std::cos (th) * wc;
            const double c1 = -2.0 * re, c0 = re * re + im * im;      // s^2 + c1 s + c0
            const double A0 = K * K + c1 * K + c0, A1 = 2.0 * c0 - 2.0 * K * K, A2 = K * K - c1 * K + c0;
            s[k].set (c0, 2.0 * c0, c0, A0, A1, A2);
        }
    }
    void reset() { for (int k = 0; k < kSections; ++k) s[k].reset(); }
    inline double tick (double x)
    {
        for (int k = 0; k < kSections; ++k) x = s[k].tick (x);
        return x;
    }
    double magnitude (double f, double fs) const
    {
        double m = 1.0;
        for (int k = 0; k < kSections; ++k) m *= s[k].magnitude (f, fs);
        return m;
    }

private:
    static double asinhd (double x) { return std::log (x + std::sqrt (x * x + 1.0)); }
    Biquad s[kSections];
};

//==============================================================================
// Schroeder allpass on its own buffer, whole-sample delay
class Allpass
{
public:
    Allpass() : len (1), g (0.5) {}
    void allocate (int maxLen) { d.allocate (maxLen + 2); }
    void clear() { d.clear(); }
    void setLength (int n) { len = n < 1 ? 1 : (n > d.capacity() - 1 ? d.capacity() - 1 : n); }
    void setGain (double gain) { g = gain; }
    inline double tick (double x)
    {
        const double v = d.tap (len - 1);              // the value written len samples ago
        const double w = x + g * v;
        d.write (w);
        return v - g * w;
    }
private:
    DelayLine d;
    int len;
    double g;
};

} // namespace tbsrv

#endif
