#pragma once
// MixAura DSP building blocks. Everything is allocated in prepare(); the per-sample functions never allocate.
#include <cmath>
#include <vector>
#include <algorithm>

namespace mixaura
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToLin (float db) noexcept { return std::pow (10.0f, db / 20.0f); }
inline float linToDb (float v) noexcept { return 20.0f * std::log10 (std::max (v, 1.0e-9f)); }
inline float safe (float v, float lo, float hi, float fallback) noexcept
{
    return std::isfinite (v) ? std::clamp (v, lo, hi) : fallback;
}

enum class FilterType { Peak, LowShelf, HighShelf, HighPass, LowPass, BandPass };

/** Stereo RBJ biquad (transposed direct form II, double precision state). */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double targetB0 = 1, targetB1 = 0, targetB2 = 0, targetA1 = 0, targetA2 = 0;
    double stepB0 = 0, stepB1 = 0, stepB2 = 0, stepA1 = 0, stepA2 = 0;
    int coefficientRampRemaining = 0;
    bool coefficientsInitialized = false;
    double z1[2] {}, z2[2] {};

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0; }

    void setTargetCoefficients (double nb0, double nb1, double nb2, double na1, double na2) noexcept
    {
        if (! coefficientsInitialized)
        {
            b0 = targetB0 = nb0; b1 = targetB1 = nb1; b2 = targetB2 = nb2;
            a1 = targetA1 = na1; a2 = targetA2 = na2;
            coefficientsInitialized = true;
            coefficientRampRemaining = 0;
            return;
        }

        // Do not restart a ramp when the host repeats unchanged automation values each block.
        if (nb0 == targetB0 && nb1 == targetB1 && nb2 == targetB2 && na1 == targetA1 && na2 == targetA2)
            return;

        targetB0 = nb0; targetB1 = nb1; targetB2 = nb2; targetA1 = na1; targetA2 = na2;
        constexpr int rampSamples = 64;
        coefficientRampRemaining = rampSamples;
        stepB0 = (targetB0 - b0) / rampSamples;
        stepB1 = (targetB1 - b1) / rampSamples;
        stepB2 = (targetB2 - b2) / rampSamples;
        stepA1 = (targetA1 - a1) / rampSamples;
        stepA2 = (targetA2 - a2) / rampSamples;
    }

    inline void smoothCoefficients() noexcept
    {
        if (coefficientRampRemaining <= 0) return;
        b0 += stepB0; b1 += stepB1; b2 += stepB2; a1 += stepA1; a2 += stepA2;
        if (--coefficientRampRemaining == 0)
        {
            b0 = targetB0; b1 = targetB1; b2 = targetB2; a1 = targetA1; a2 = targetA2;
        }
    }

    void design (FilterType type, double fs, double freq, double q, double gainDb) noexcept
    {
        freq = std::clamp (freq, 10.0, fs * 0.45);
        q = std::max (q, 0.05);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * kPi * freq / fs;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        double nb0 = 1, nb1 = 0, nb2 = 0, na0 = 1, na1 = 0, na2 = 0;

        switch (type)
        {
            case FilterType::Peak:
                nb0 = 1 + alpha * A; nb1 = -2 * cw; nb2 = 1 - alpha * A;
                na0 = 1 + alpha / A; na1 = -2 * cw; na2 = 1 - alpha / A;
                break;
            case FilterType::LowShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                nb0 = A * ((A + 1) - (A - 1) * cw + s);
                nb1 = 2 * A * ((A - 1) - (A + 1) * cw);
                nb2 = A * ((A + 1) - (A - 1) * cw - s);
                na0 = (A + 1) + (A - 1) * cw + s;
                na1 = -2 * ((A - 1) + (A + 1) * cw);
                na2 = (A + 1) + (A - 1) * cw - s;
                break;
            }
            case FilterType::HighShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                nb0 = A * ((A + 1) + (A - 1) * cw + s);
                nb1 = -2 * A * ((A - 1) + (A + 1) * cw);
                nb2 = A * ((A + 1) + (A - 1) * cw - s);
                na0 = (A + 1) - (A - 1) * cw + s;
                na1 = 2 * ((A - 1) - (A + 1) * cw);
                na2 = (A + 1) - (A - 1) * cw - s;
                break;
            }
            case FilterType::HighPass:
                nb0 = (1 + cw) / 2; nb1 = -(1 + cw); nb2 = (1 + cw) / 2;
                na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha;
                break;
            case FilterType::LowPass:
                nb0 = (1 - cw) / 2; nb1 = 1 - cw; nb2 = (1 - cw) / 2;
                na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha;
                break;
            case FilterType::BandPass:
                // Constant-0-dB peak band-pass, suitable for narrow-band resonance analysis.
                nb0 = alpha; nb1 = 0; nb2 = -alpha;
                na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha;
                break;
        }
        setTargetCoefficients (nb0 / na0, nb1 / na0, nb2 / na0, na1 / na0, na2 / na0);
    }

    inline float process (float x, int ch) noexcept
    {
        // Advance the shared coefficient ramp once per stereo frame, before channel 0.
        // Both channels therefore use identical coefficients and retain stereo symmetry.
        if (ch == 0) smoothCoefficients();
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }
};


/** Stereo-linked vocal noise gate with hysteresis, hold, and smoothed gain. */
struct NoiseGate
{
    float env = 0.0f, gain = 1.0f;
    int holdSamples = 0;
    float attackCoef = 0.0f, releaseCoef = 0.0f;
    void prepare (double fs) noexcept
    {
        attackCoef = (float) std::exp (-1.0 / (0.004 * fs));
        releaseCoef = (float) std::exp (-1.0 / (0.140 * fs));
        reset();
    }
    void reset() noexcept { env = 0.0f; gain = 1.0f; holdSamples = 0; }
    inline float process (float l, float r, float cleanAmount, double fs) noexcept
    {
        const float detector = std::max (std::abs (l), std::abs (r));
        const float c = detector > env ? attackCoef : releaseCoef;
        env = c * env + (1.0f - c) * detector;
        const float amount = std::clamp (cleanAmount, 0.0f, 1.0f);
        const float threshold = dbToLin (-68.0f + 15.0f * amount);
        const float closeThreshold = threshold * 0.72f;
        const int hold = (int) (0.045 * fs);
        if (env >= threshold) holdSamples = hold;
        else if (holdSamples > 0) --holdSamples;
        const bool open = env >= closeThreshold || holdSamples > 0;
        const float target = open ? 1.0f : dbToLin (-24.0f * amount);
        const float coef = target > gain ? attackCoef : releaseCoef;
        gain = coef * gain + (1.0f - coef) * target;
        return gain;
    }
};

/** Adaptive multi-band resonance suppressor for CLEAN.
    Each band listens for persistent narrow-band energy and dynamically subtracts only
    a controlled portion of that band from the signal. The detector is stereo-linked;
    gain reduction is smoothed independently per band to avoid zippering and pumping. */
struct CleanResonance
{
    static constexpr int numBands = 6;
    Biquad bands[numBands];
    Biquad referenceBands[numBands];
    float env[numBands] {};
    float referenceEnv[numBands] {};
    float gain[numBands] {};
    float attackCoef = 0.0f, releaseCoef = 0.0f;
    float amount = 0.0f;
    static constexpr double frequencies[numBands] = { 420.0, 900.0, 1800.0, 3200.0, 4800.0, 6800.0 };
    static constexpr double qs[numBands] = { 3.0, 3.2, 3.5, 3.8, 3.5, 3.0 };

    void reset() noexcept
    {
        for (auto& b : bands) b.reset();
        for (auto& b : referenceBands) b.reset();
        for (int i = 0; i < numBands; ++i) { env[i] = 0.0f; referenceEnv[i] = 0.0f; gain[i] = 1.0f; }
    }

    void design (double fs, float cleanAmount) noexcept
    {
        amount = std::clamp (cleanAmount, 0.0f, 1.0f);
        attackCoef = (float) std::exp (-1.0 / (0.008 * fs));
        releaseCoef = (float) std::exp (-1.0 / (0.120 * fs));
        for (int i = 0; i < numBands; ++i)
        {
            const double f = std::min (frequencies[i], fs * 0.40);
            bands[i].design (FilterType::BandPass, fs, f, qs[i], 0.0);
            referenceBands[i].design (FilterType::BandPass, fs, f, 0.7071, 0.0);
        }
    }

    inline void processStereo (float& left, float& right) noexcept
    {
        if (amount <= 0.0001f) return;
        const float inL = left, inR = right;
        float outL = inL, outR = inR;
        for (int i = 0; i < numBands; ++i)
        {
            const float bl = bands[i].process (inL, 0);
            const float br = bands[i].process (inR, 1);
            const float wideL = referenceBands[i].process (inL, 0);
            const float wideR = referenceBands[i].process (inR, 1);
            const float detector = std::max (std::abs (bl), std::abs (br));
            const float reference = std::max (std::abs (wideL), std::abs (wideR));
            const float ec = detector > env[i] ? attackCoef : releaseCoef;
            env[i] = ec * env[i] + (1.0f - ec) * detector;
            referenceEnv[i] = ec * referenceEnv[i] + (1.0f - ec) * reference;

            // Compare narrow-band energy with its wider local reference instead of
            // using an absolute dBFS threshold that would mistake quiet harmonics for defects.
            const float dominance = env[i] / std::max (referenceEnv[i], 1.0e-5f);
            const float dominanceAmount = std::clamp ((dominance - 0.62f) / 0.38f, 0.0f, 1.0f);
            const float audibleFloor = dbToLin (-48.0f);
            const float levelAmount = std::clamp ((linToDb (env[i]) + 48.0f) / 18.0f, 0.0f, 1.0f);
            const float maxReductionDb = 3.5f * amount;
            const float reductionDb = env[i] > audibleFloor
                ? maxReductionDb * dominanceAmount * levelAmount : 0.0f;
            const float target = dbToLin (-reductionDb);
            const float gc = target < gain[i] ? attackCoef : releaseCoef;
            gain[i] = gc * gain[i] + (1.0f - gc) * target;
            const float reduction = 1.0f - gain[i];
            outL -= bl * reduction;
            outR -= br * reduction;
        }
        left = outL;
        right = outR;
    }
};
/** Vocal de-esser with a dedicated sibilance detector and split-band attenuation.
    The detector listens to a broad 4.5–12 kHz region while only the upper crossover band
    is attenuated. This avoids reacting to ordinary vocal fundamentals and low-mid energy. */
struct DeEsser
{
    Biquad detectorHp, detectorLp;
    float env = 0.0f, gain = 1.0f, lastGrDb = 0.0f;
    float detectorAttack = 0.0f, detectorRelease = 0.0f;
    float gainAttack = 0.0f, gainRelease = 0.0f;
    float thresholdDb = -32.0f, ratio = 8.0f, rangeDb = 7.0f;

    void prepare (double fs) noexcept
    {
        detectorHp.design (FilterType::HighPass, fs, 4500.0, 0.7071, 0.0);
        detectorLp.design (FilterType::LowPass, fs, std::min (12000.0, fs * 0.40), 0.7071, 0.0);
        detectorAttack = (float) std::exp (-1.0 / (0.0005 * fs));
        detectorRelease = (float) std::exp (-1.0 / (0.070 * fs));
        gainAttack = (float) std::exp (-1.0 / (0.0008 * fs));
        gainRelease = (float) std::exp (-1.0 / (0.080 * fs));
        reset();
    }

    void reset() noexcept
    {
        detectorHp.reset(); detectorLp.reset();
        env = 0.0f; gain = 1.0f; lastGrDb = 0.0f;
    }

    void setAmount (float amount) noexcept
    {
        const float a = std::clamp (amount, 0.0f, 1.0f);
        thresholdDb = -14.0f - 24.0f * a;
        ratio = 2.0f + 8.0f * a;
        rangeDb = 1.0f + 9.0f * a;
    }

    inline float process (float left, float right, float amount) noexcept
    {
        if (amount <= 0.0001f)
        {
            gain = 1.0f; env = 0.0f; lastGrDb = 0.0f;
            return 1.0f;
        }
        const float dl = detectorLp.process (detectorHp.process (left, 0), 0);
        const float dr = detectorLp.process (detectorHp.process (right, 1), 1);
        const float detector = std::max (std::abs (dl), std::abs (dr));
        const float ec = detector > env ? detectorAttack : detectorRelease;
        env = ec * env + (1.0f - ec) * detector;
        const float overDb = linToDb (env) - thresholdDb;
        const float reductionDb = overDb > 0.0f
            ? std::min (rangeDb, overDb * (1.0f - 1.0f / ratio)) : 0.0f;
        const float target = dbToLin (-reductionDb);
        const float gc = target < gain ? gainAttack : gainRelease;
        gain = gc * gain + (1.0f - gc) * target;
        lastGrDb = linToDb (gain);
        return gain;
    }
};

/** Feed-forward, stereo-linked peak compressor with soft knee. */
struct Compressor
{
    float threshold = -18, ratio = 4, knee = 6, makeupDb = 0;
    float attCoef = 0, relCoef = 0, env = 0, lastGrDb = 0;

    void setTimes (double fs, float attackMs, float releaseMs) noexcept
    {
        attCoef = (float) std::exp (-1.0 / (std::max (0.05f, attackMs) * 0.001 * fs));
        relCoef = (float) std::exp (-1.0 / (std::max (1.0f, releaseMs) * 0.001 * fs));
    }

    void reset() noexcept { env = 0; lastGrDb = 0; }

    inline float gainDb (float inDb) const noexcept
    {
        const float over = inDb - threshold;
        float outDb;
        if (knee > 0 && 2 * std::abs (over) <= knee)
            outDb = inDb + (1 / ratio - 1) * (over + knee / 2) * (over + knee / 2) / (2 * knee);
        else if (over > 0)
            outDb = threshold + over / ratio;
        else
            outDb = inDb;
        return outDb - inDb;
    }

    /** Returns the linear gain to apply for this stereo sample pair. */
    inline float process (float detector) noexcept
    {
        const float level = std::abs (detector);
        const float c = level > env ? attCoef : relCoef;
        env = c * env + (1 - c) * level;
        lastGrDb = gainDb (linToDb (env));
        return dbToLin (lastGrDb + makeupDb);
    }
};

/** Fractional delay line with linear interpolation. */
struct DelayLine
{
    std::vector<float> buf;
    int write = 0;

    void prepare (int maxSamples) { buf.assign ((size_t) std::max (4, maxSamples + 2), 0.0f); write = 0; }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); write = 0; }

    inline void push (float x) noexcept
    {
        buf[(size_t) write] = x;
        if (++write >= (int) buf.size()) write = 0;
    }

    inline float read (float delaySamples) const noexcept
    {
        const int size = (int) buf.size();
        delaySamples = std::clamp (delaySamples, 1.0f, (float) (size - 2));
        float pos = (float) write - delaySamples;
        while (pos < 0) pos += (float) size;
        const int i0 = (int) pos;
        const int i1 = (i0 + 1) % size;
        const float frac = pos - (float) i0;
        return buf[(size_t) i0] + frac * (buf[(size_t) i1] - buf[(size_t) i0]);
    }
};

/** Brickwall look-ahead peak limiter (stereo-linked). */
struct LookaheadLimiter
{
    std::vector<float> delayL, delayR, req;
    int pos = 0, length = 1;
    float gain = 1, relCoef = 0.999f, ceiling = 0.06f, lastGrDb = 0;

    void prepare (double fs)
    {
        length = std::max (1, (int) std::round (fs * 0.0015));
        delayL.assign ((size_t) length, 0.0f);
        delayR.assign ((size_t) length, 0.0f);
        req.assign ((size_t) length, 1.0f);
        relCoef = (float) std::exp (-1.0 / (0.08 * fs));
        pos = 0; gain = 1;
    }

    void reset() noexcept
    {
        std::fill (delayL.begin(), delayL.end(), 0.0f);
        std::fill (delayR.begin(), delayR.end(), 0.0f);
        std::fill (req.begin(), req.end(), 1.0f);
        gain = 1; pos = 0;
    }

    inline void process (float& l, float& r) noexcept
    {
        const float peak = std::max (std::abs (l), std::abs (r));
        req[(size_t) pos] = peak > ceiling ? ceiling / peak : 1.0f;
        float target = 1.0f;
        for (int i = 0; i < length; ++i) target = std::min (target, req[(size_t) i]);
        gain = target < gain ? target : target + relCoef * (gain - target);
        const float dl = delayL[(size_t) pos], dr = delayR[(size_t) pos];
        delayL[(size_t) pos] = l; delayR[(size_t) pos] = r;
        if (++pos >= length) pos = 0;
        l = dl * gain; r = dr * gain;
        lastGrDb = linToDb (gain);
    }
};

/** Soft clipper that never exceeds +-ceiling (used inside the oversampled true-peak stage). */
inline float softClip (float x, float ceiling) noexcept
{
    const float t = ceiling * 0.85f, a = std::abs (x);
    if (a <= t) return x;
    const float y = t + (ceiling - t) * std::tanh ((a - t) / (ceiling - t));
    return std::copysign (std::min (y, ceiling), x);
}
} // namespace mixaura
