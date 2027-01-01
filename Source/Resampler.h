// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>

// Streaming sample rate converter (Kaiser-windowed sinc, filtered below the lower of the two Nyquist limits).
// Positions are counted with integers, so it never drifts however long it runs.
class StreamResampler
{
public:
    void prepare (int inputRate, int outputRate, int maxPush)
    {
        in = inputRate;
        out = outputRate;
        const double scale = juce::jmin (1.0, (double) out / in), cutoff = 0.92 * scale;
        half = (int) std::ceil (24.0 / scale);
        taps = 2 * half;

        table.assign ((size_t) ((phases + 1) * taps), 0.0f);
        const double beta = 9.0;
        for (int p = 0; p <= phases; ++p)
        {
            double sum = 0;
            auto* row = table.data() + p * taps;
            for (int i = 0; i < taps; ++i)
            {
                const double x = (i - half + 1) - (double) p / phases, r = x / half;
                const double sinc = std::abs (x) < 1e-9 ? cutoff : std::sin (pi * cutoff * x) / (pi * x);
                const double win = std::abs (r) >= 1.0 ? 0.0 : bessel (beta * std::sqrt (1.0 - r * r)) / bessel (beta);
                row[i] = (float) (sinc * win);
                sum += sinc * win;
            }
            for (int i = 0; i < taps; ++i) row[i] = (float) (row[i] / sum);
        }
        size = juce::nextPowerOfTwo (2 * (maxPush + taps + 8));
        reset();
    }

    void reset()
    {
        ring.assign ((size_t) size * 2, 0.0f);      // written twice, so every window is contiguous
        written = taps;                             // silence before the start
        next = taps;
        phase = 0;
    }

    int halfWidth() const { return half; }

    void push (const float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const auto w = (size_t) (written++ & (size - 1));
            ring[w] = ring[w + (size_t) size] = x != nullptr ? x[i] : 0.0f;
        }
    }

    int pop (float* y, int maxOut)
    {
        int n = 0;
        while (n < maxOut && next + half < written)
        {
            const double pos = (double) phase * phases / out;
            const int p = (int) pos;
            const float f = (float) (pos - p);
            const float* a = table.data() + p * taps;
            const float* b = a + taps;
            const float* x = ring.data() + ((next - half + 1) & (size - 1));
            float s0 = 0, s1 = 0;
            for (int i = 0; i < taps; ++i) { s0 += x[i] * a[i]; s1 += x[i] * b[i]; }
            y[n++] = s0 + f * (s1 - s0);

            phase += in;
            while (phase >= out) { phase -= out; ++next; }
        }
        return n;
    }

private:
    static constexpr int phases = 512;
    static constexpr double pi = juce::MathConstants<double>::pi;
    static double bessel (double x)
    {
        double sum = 1, term = 1;
        for (int k = 1; k < 40; ++k) { term *= (x / (2 * k)) * (x / (2 * k)); sum += term; }
        return sum;
    }

    int in = 1, out = 1, half = 0, taps = 0, size = 0;
    juce::int64 written = 0, next = 0;
    int phase = 0;
    std::vector<float> table, ring;
};

// Runs code that needs its own sample rate inside a host running at another one.
class RateAdapter
{
public:
    void prepare (double hostRate, double innerRate, int maxBlock)
    {
        const int h = juce::roundToInt (hostRate), m = juce::roundToInt (innerRate);
        down.prepare (h, m, maxBlock + 2048);
        up.prepare (m, h, innerSize (hostRate, innerRate, maxBlock) + 2048);
        const double r = hostRate / innerRate;
        latency = (int) std::ceil (up.halfWidth() * r + r) + down.halfWidth() + 2;

        // Fill both filters with silence, so every block returns as many samples as it takes.
        std::vector<float> zeros (4096);
        down.push (nullptr, latency);
        for (int n; (n = down.pop (zeros.data(), 4096)) > 0;) up.push (nullptr, n);
        inner.assign ((size_t) innerSize (hostRate, innerRate, maxBlock), 0.0f);
    }
    static int innerSize (double hostRate, double innerRate, int maxBlock) { return (int) std::ceil (maxBlock * innerRate / hostRate) + 2; }
    int getLatency() const { return latency; }

    template <typename Fn> void process (float* data, int n, Fn&& fn)
    {
        down.push (data, n);
        for (int k; (k = down.pop (inner.data(), (int) inner.size())) > 0;)
        {
            fn (inner.data(), k);
            up.push (inner.data(), k);
        }
        const int got = up.pop (data, n);
        jassert (got == n);
        for (int i = got; i < n; ++i) data[i] = 0.0f;
    }

private:
    StreamResampler down, up;
    std::vector<float> inner;
    int latency = 0;
};
