// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>

// Small building blocks: a stereo biquad, a delay line and the room reverb.

struct Biquad
{
    struct Coeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    Coeffs c;
    double z1[2] {}, z2[2] {};

    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }

    float process (int ch, float x)
    {
        const double y = c.b0 * x + z1[ch];
        z1[ch] = c.b1 * x - c.a1 * y + z2[ch];
        z2[ch] = c.b2 * x - c.a2 * y;
        return (float) y;
    }

    static Coeffs norm (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    // f is kept under Nyquist so the filters stay stable at every sample rate.
    static double w0 (double fs, double f) { return juce::MathConstants<double>::twoPi * juce::jlimit (5.0, fs * 0.47, f) / fs; }

    static Coeffs highPass (double fs, double f, double q = 0.7071)
    {
        const double w = w0 (fs, f), cs = std::cos (w), al = std::sin (w) / (2 * q);
        return norm ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    static Coeffs lowPass (double fs, double f, double q = 0.7071)
    {
        const double w = w0 (fs, f), cs = std::cos (w), al = std::sin (w) / (2 * q);
        return norm ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    static Coeffs peak (double fs, double f, double q, double db)
    {
        const double a = std::pow (10.0, db / 40), w = w0 (fs, f), cs = std::cos (w), al = std::sin (w) / (2 * q);
        return norm (1 + al * a, -2 * cs, 1 - al * a, 1 + al / a, -2 * cs, 1 - al / a);
    }
    static Coeffs shelf (double fs, double f, double db, bool isHigh)
    {
        const double a = std::pow (10.0, db / 40), w = w0 (fs, f), s = isHigh ? -1.0 : 1.0;
        const double cs = std::cos (w), k = std::sin (w) * std::sqrt (2.0) * std::sqrt (a);
        return norm (a * ((a + 1) - s * (a - 1) * cs + k), s * 2 * a * ((a - 1) - s * (a + 1) * cs),
                     a * ((a + 1) - s * (a - 1) * cs - k),
                     (a + 1) + s * (a - 1) * cs + k, -s * 2 * ((a - 1) + s * (a + 1) * cs),
                     (a + 1) + s * (a - 1) * cs - k);
    }
};

// Fractional delay, used for the travel time of the Distance knob and to line up bypassed audio.
class DelayLine
{
public:
    void prepare (int maxDelay)
    {
        const auto size = juce::nextPowerOfTwo (maxDelay + 4);
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); }

    void write (float l, float r) { buf[0][(size_t) w] = l; buf[1][(size_t) w] = r; }
    float read (int ch, float delay) const
    {
        const int i = (int) delay;
        const float f = delay - (float) i, a = buf[ch][(size_t) ((w - i) & mask)];
        return f <= 0.0f ? a : a + f * (buf[ch][(size_t) ((w - i - 1) & mask)] - a);
    }
    void advance() { w = (w + 1) & mask; }

private:
    std::vector<float> buf[2];
    int mask = 0, w = 0;
};

// A short, dark studio room: eight damped delays mixed through a Hadamard matrix.
class Room
{
public:
    void prepare (double fs)
    {
        static constexpr double ms[8] { 11.3, 13.9, 17.1, 19.7, 23.3, 27.1, 31.9, 37.3 };
        constexpr double rt60 = 0.42;
        for (int i = 0; i < 8; ++i)
        {
            len[i] = juce::jmax (1, (int) (fs * ms[i] / 1000.0));
            line[i].assign ((size_t) len[i], 0.0f);
            gain[i] = (float) std::pow (10.0, -3.0 * ms[i] / 1000.0 / rt60);
        }
        damp = (float) std::exp (-juce::MathConstants<double>::twoPi * 4200.0 / fs);
        lowCut = (float) std::exp (-juce::MathConstants<double>::twoPi * 140.0 / fs);
        reset();
    }
    void reset()
    {
        for (int i = 0; i < 8; ++i) { std::fill (line[i].begin(), line[i].end(), 0.0f); pos[i] = 0; lp[i] = 0; }
        hp[0] = hp[1] = 0;
    }
    void process (float l, float r, float& outL, float& outR)
    {
        hp[0] = l + lowCut * (hp[0] - l);
        hp[1] = r + lowCut * (hp[1] - r);
        const float in[2] { l - hp[0], r - hp[1] };

        float v[8];
        for (int i = 0; i < 8; ++i)
        {
            const float d = line[i][(size_t) pos[i]];
            lp[i] = d + damp * (lp[i] - d);
            v[i] = lp[i] * gain[i];
        }
        outL = (v[0] - v[2] + v[4] - v[6]) * 0.5f;
        outR = (v[1] - v[3] + v[5] - v[7]) * 0.5f;

        for (int h = 1; h < 8; h *= 2)
            for (int i = 0; i < 8; i += 2 * h)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[j], b = v[j + h];
                    v[j] = a + b;
                    v[j + h] = a - b;
                }
        for (int i = 0; i < 8; ++i)
        {
            line[i][(size_t) pos[i]] = v[i] * 0.35355339f + in[i & 1];
            if (++pos[i] >= len[i]) pos[i] = 0;
        }
    }

private:
    std::vector<float> line[8];
    int len[8] {}, pos[8] {};
    float gain[8] {}, lp[8] {}, hp[2] {}, damp = 0, lowCut = 0;
};
