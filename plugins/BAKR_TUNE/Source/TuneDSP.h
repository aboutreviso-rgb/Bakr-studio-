#pragma once
// BAKR TUNE - moteur audio
//   PitchDetector : détection de la hauteur (YIN sur signal décimé + affinage à pleine résolution)
//   Corrector     : choix de la note cible et vitesse de correction (retune, humaniser, tolérance)
//   Psola         : transposition TD-PSOLA synchronisée sur la période (préserve le timbre de la voix)
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace btune
{
constexpr double kPi = 3.14159265358979323846;

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (double fs, double fc, double q, bool high)
    {
        const double w = 2.0 * kPi * fc / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        if (high) { b0 = (1.0 + c) / 2.0 / a0; b1 = -(1.0 + c) / a0; }
        else      { b0 = (1.0 - c) / 2.0 / a0; b1 = (1.0 - c) / a0; }
        b2 = b0; a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0;
    }
    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
};

//==============================================================================
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dec = std::max (1, (int) std::floor (fs / 11000.0));
        fsd = fs / dec;
        const double fc = std::min (1900.0, fsd * 0.4);
        hp.set (fs, 55.0, 0.7071, true);
        lp1.set (fs, fc, 0.5412, false);
        lp2.set (fs, fc, 1.3066, false);
        hp.reset(); lp1.reset(); lp2.reset();

        maxTauAbs = (int) std::ceil (fsd / 60.0) + 2;
        win = maxTauAbs;
        need = win + maxTauAbs + 2;
        size = 1; while (size < need * 2) size <<= 1;
        ring.assign ((size_t) size, 0.0f); mask = size - 1;

        needFull = need * dec + 4 * dec + 8;
        sizeFull = 1; while (sizeFull < needFull * 2) sizeFull <<= 1;
        ringFull.assign ((size_t) sizeFull, 0.0f); maskFull = sizeFull - 1;

        lin.assign ((size_t) need, 0.0f);
        d.assign ((size_t) maxTauAbs + 3, 0.0f);
        w = wFull = 0; decCount = 0; level = 0;
    }

    void setRange (float lo, float hi) { minHz = lo; maxHz = hi; }

    void push (float x)
    {
        const float y = lp2.process (lp1.process (hp.process (x)));
        ringFull[(size_t) (wFull & maskFull)] = y; ++wFull;
        if (++decCount >= dec) { decCount = 0; ring[(size_t) (w & mask)] = y; ++w; }
    }

    // Renvoie la fréquence fondamentale (Hz) ou 0 si pas de voix / son non voisé
    float detect (float gateRms)
    {
        if (w < need) return 0.0f;
        for (int i = 0; i < need; ++i) lin[(size_t) i] = ring[(size_t) ((w - need + i) & mask)];

        double e = 0;
        for (int i = 0; i < need; ++i) e += (double) lin[(size_t) i] * lin[(size_t) i];
        level = (float) std::sqrt (e / need);
        if (level < gateRms) return 0.0f;

        const int tMin = std::max (2, (int) std::floor (fsd / maxHz));
        const int tMax = std::min (maxTauAbs, (int) std::ceil (fsd / minHz));
        if (tMax <= tMin + 2) return 0.0f;

        // YIN : fonction de différence normalisée cumulée
        d[0] = 1.0f;
        double run = 0;
        const float* a = lin.data();
        for (int t = 1; t <= tMax + 1; ++t)
        {
            const float* b = a + t;
            double s = 0;
            for (int i = 0; i < win; ++i) { const float x = a[i] - b[i]; s += (double) x * x; }
            run += s;
            d[(size_t) t] = run > 0 ? (float) (s * t / run) : 1.0f;
        }

        int tau = -1;
        for (int t = tMin; t <= tMax; ++t)
            if (d[(size_t) t] < 0.15f)
            {
                while (t + 1 <= tMax && d[(size_t) t + 1] < d[(size_t) t]) ++t;
                tau = t; break;
            }
        if (tau < 0)
        {
            int best = tMin;
            for (int t = tMin; t <= tMax; ++t) if (d[(size_t) t] < d[(size_t) best]) best = t;
            if (d[(size_t) best] < 0.30f) tau = best; else return 0.0f;
        }
        confidence = 1.0f - d[(size_t) tau];

        const float x0 = d[(size_t) tau - 1], x1 = d[(size_t) tau], x2 = d[(size_t) tau + 1];
        const float den = x0 + x2 - 2.0f * x1;
        float sh = std::abs (den) > 1.0e-9f ? 0.5f * (x0 - x2) / den : 0.0f;
        sh = std::clamp (sh, -1.0f, 1.0f);
        const double coarse = (tau + sh) * dec;   // période en échantillons pleine résolution
        return (float) (fs / refine (coarse));
    }

    float getLevel() const { return level; }
    float getConfidence() const { return confidence; }

private:
    // Affinage de la période à pleine résolution autour de l'estimation grossière
    double refine (double coarse)
    {
        if (dec == 1) return coarse;
        const int tLo = std::max (2, (int) std::floor (coarse) - dec - 1);
        const int tHi = (int) std::ceil (coarse) + dec + 1;
        const int W = std::min (win * dec, (int) (wFull - tHi - 2));
        if (W < 32 || tHi + W + 2 > needFull) return coarse;
        const int64_t start = wFull - W - tHi - 1;
        double best = 1e300; int bt = -1;
        double vals[64];
        if (tHi - tLo + 1 > 60) return coarse;
        for (int t = tLo; t <= tHi; ++t)
        {
            double s = 0;
            for (int i = 0; i < W; ++i)
            {
                const float x = ringFull[(size_t) ((start + i) & maskFull)] - ringFull[(size_t) ((start + i + t) & maskFull)];
                s += (double) x * x;
            }
            vals[t - tLo] = s;
            if (s < best) { best = s; bt = t; }
        }
        if (bt <= tLo || bt >= tHi) return coarse;
        const double y0 = vals[bt - 1 - tLo], y1 = vals[bt - tLo], y2 = vals[bt + 1 - tLo];
        const double den = y0 + y2 - 2.0 * y1;
        const double sh = std::abs (den) > 1e-20 ? std::clamp (0.5 * (y0 - y2) / den, -1.0, 1.0) : 0.0;
        return bt + sh;
    }

    double fs = 44100, fsd = 11025;
    int dec = 4, win = 0, need = 0, needFull = 0, maxTauAbs = 0;
    int size = 0, mask = 0, sizeFull = 0, maskFull = 0, decCount = 0;
    int64_t w = 0, wFull = 0;
    float minHz = 70, maxHz = 900, level = 0, confidence = 0;
    std::vector<float> ring, ringFull, lin, d;
    Biquad hp, lp1, lp2;
};

//==============================================================================
// Choix de la note cible + lissage de la correction (en demi-tons)
struct Corrector
{
    double shift = 0;
    int target = -1;
    double held = 0;
    bool wasVoiced = false;
    double hysteresis = 0.18;

    void reset() { shift = 0; target = -1; held = 0; wasVoiced = false; }

    // allowed : masque de 12 bits (classes de hauteur autorisées, bit 0 = Do)
    double update (bool voiced, double midi, int allowed, double dt, double speedMs, double humanize, double flexCents)
    {
        if (! voiced) { wasVoiced = false; target = -1; held = 0; return shift; }
        if ((allowed & 0xfff) == 0)
        {
            target = -1;
            shift += (0.0 - shift) * (1.0 - std::exp (-dt / 0.05));
            wasVoiced = true;
            return shift;
        }

        const int c = (int) std::lround (midi);
        int best = -1; double bd = 1e9;
        for (int k = c - 7; k <= c + 7; ++k)
            if ((allowed >> (((k % 12) + 12) % 12)) & 1)
            {
                const double dd = std::abs (k - midi);
                if (dd < bd) { bd = dd; best = k; }
            }
        // hystérésis : on garde la note précédente tant qu'elle reste presque aussi proche
        if (target >= 0 && best != target && ((allowed >> (target % 12)) & 1) && std::abs (target - midi) < bd + hysteresis)
            best = target;
        if (best != target) { target = best; held = 0; } else held += dt;

        double e = target - midi;
        if (flexCents > 0.5)
        {
            const double a = std::abs (e) * 100.0;
            const double k = std::clamp ((a - flexCents * 0.5) / (flexCents * 0.5), 0.0, 1.0);
            e *= k;
        }
        const double tau = speedMs * 0.001 + humanize * 0.18 * std::clamp ((held - 0.12) / 0.3, 0.0, 1.0);
        if (! wasVoiced) shift = speedMs <= 60.0 ? e : 0.5 * e;
        else shift += (e - shift) * (tau <= 1.0e-4 ? 1.0 : 1.0 - std::exp (-dt / tau));
        wasVoiced = true;
        return shift;
    }
};

//==============================================================================
// Transposition TD-PSOLA (jusqu'à 2 canaux, mêmes marques pour les deux)
class Psola
{
public:
    static constexpr int kMaxCh = 2;

    void prepare (double sampleRate, double minHz, double minFormantFactor)
    {
        fs = sampleRate;
        tMax = (int) std::ceil (fs / minHz);
        hMaxOut = (int) std::ceil (tMax / minFormantFactor) + 4;
        latency = hMaxOut + (int) std::ceil (1.5 * tMax) + 40;
        const int needed = latency + 2 * hMaxOut + 2 * tMax + 256;
        size = 1; while (size < needed * 2) size <<= 1;
        mask = size - 1;
        for (int c = 0; c < kMaxCh; ++c) { in[c].assign ((size_t) size, 0.0f); out[c].assign ((size_t) size, 0.0f); }
        unvoicedT = std::max (32.0, fs * 0.005);
        n = 0; nextA = 0; nextS = 0; mHead = mTail = 0;
        period = unvoicedT; ratio = 1; voiced = false; ff = 1;
    }

    int getLatency() const { return latency; }
    int getMaxPeriod() const { return tMax; }

    void setPitch (double periodSamples, double r, bool isVoiced)
    {
        voiced = isVoiced && periodSamples > 8 && periodSamples <= tMax;
        if (voiced) period = periodSamples;
        ratio = std::clamp (r, 0.5, 2.0);
    }
    void setFormant (double f) { ff = std::max (f, 0.5); }

    // x : entrée, y : sortie traitée, dry : entrée retardée de la latence
    void process (const float* x, float* y, float* dry, int numCh)
    {
        for (int c = 0; c < numCh; ++c) in[c][(size_t) (n & mask)] = x[c];

        const double T = voiced ? period : unvoicedT;
        while (nextA + T + 3.0 <= (double) n)
        {
            if (mTail - mHead < kMarks) { marks[(size_t) (mTail & (kMarks - 1))] = { nextA, T, voiced ? ratio : 1.0 }; ++mTail; }
            nextA += T;
        }

        while (nextS - hMaxOut <= (double) (n - latency + 1))
        {
            if (mTail == mHead) { nextS += unvoicedT; continue; }
            while (mTail - mHead > 1 && std::abs (mark (1).pos - nextS) <= std::abs (mark (0).pos - nextS)) ++mHead;
            const Mark m = mark (0);
            const double s = nextS;
            const double hOut = m.T / ff;
            const int64_t j0 = (int64_t) std::ceil (s - hOut), j1 = (int64_t) std::floor (s + hOut);
            for (int64_t j = j0; j <= j1; ++j)
            {
                const double u = (j - s) / hOut;
                const float wv = (float) (0.5 + 0.5 * std::cos (kPi * u));
                const double rp = m.pos + (j - s) * ff;
                for (int c = 0; c < numCh; ++c) out[c][(size_t) (j & mask)] += wv * interp (in[c], rp);
            }
            nextS += m.T / m.ratio;
        }

        const int64_t r = n - latency;
        for (int c = 0; c < numCh; ++c)
        {
            const size_t ri = (size_t) (r & mask);
            y[c] = out[c][ri]; out[c][ri] = 0.0f;
            dry[c] = in[c][ri];
        }
        ++n;
    }

private:
    struct Mark { double pos, T, ratio; };
    static constexpr int64_t kMarks = 2048;
    const Mark& mark (int64_t k) const { return marks[(size_t) ((mHead + k) & (kMarks - 1))]; }

    float interp (const std::vector<float>& b, double p) const
    {
        const double fl = std::floor (p);
        const int64_t i = (int64_t) fl;
        const float f = (float) (p - fl);
        const float y0 = b[(size_t) ((i - 1) & mask)], y1 = b[(size_t) (i & mask)], y2 = b[(size_t) ((i + 1) & mask)], y3 = b[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    double fs = 44100;
    int tMax = 630, hMaxOut = 700, latency = 2000, size = 0;
    int64_t mask = 0, n = 0;
    double nextA = 0, nextS = 0, period = 220, unvoicedT = 220, ratio = 1, ff = 1;
    bool voiced = false;
    std::vector<float> in[kMaxCh], out[kMaxCh];
    Mark marks[kMarks] {};
    int64_t mHead = 0, mTail = 0;
};
} // namespace btune
