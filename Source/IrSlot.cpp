// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#include "IrSlot.h"
#include "Params.h"

using namespace juce;

void IrSlot::prepare (double sampleRate, int maxBlock)
{
    fs = sampleRate;
    conv.prepare ({ sampleRate, (uint32) maxBlock, 2 });
    conv.reset();
    work.setSize (2, maxBlock);
    travel.prepare ((int) (sampleRate * 0.003));
    for (auto* f : { &axis, &body, &proximity, &air }) f->reset();
    for (auto* g : { &gainL, &gainR }) { g->reset (sampleRate, 0.02); g->setCurrentAndTargetValue (0.0f); }
    delay.reset (sampleRate, 0.05);
    pos.reset (sampleRate, 0.03);
    dist.reset (sampleRate, 0.03);
    idle = true;
}

// Level-matches IRs: unity gain for pink noise across the guitar range (80 Hz to 6 kHz).
static float matchingGain (const AudioBuffer<float>& ir, double rate)
{
    const int order = jlimit (12, 18, (int) std::ceil (std::log2 (jmax (4096, ir.getNumSamples()))));
    const int n = 1 << order;
    dsp::FFT fft (order);
    double loudest = 0.0;
    for (int c = 0; c < ir.getNumChannels(); ++c)
    {
        std::vector<float> d ((size_t) n * 2, 0.0f);
        FloatVectorOperations::copy (d.data(), ir.getReadPointer (c), jmin (n, ir.getNumSamples()));
        fft.performFrequencyOnlyForwardTransform (d.data());
        double sum = 0, weight = 0;
        for (int k = 1; k < n / 2; ++k)
        {
            const double f = k * rate / n;
            if (f < 80.0 || f > 6000.0) continue;
            sum += (double) d[(size_t) k] * d[(size_t) k] / f;
            weight += 1.0 / f;
        }
        if (weight > 0) loudest = jmax (loudest, sum / weight);
    }
    return loudest > 1.0e-12 ? (float) (1.0 / std::sqrt (loudest)) : 0.0f;
}

String IrSlot::load (const File& file)
{
    AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)                return "This file could not be read as audio.";
    if (reader->lengthInSamples < 1)      return "This file is empty.";
    if (reader->sampleRate < 8000.0)      return "This file has an invalid sample rate.";

    // Cab IRs last well under a second. Two seconds leaves space for room IRs without overloading the CPU.
    const int limit = (int) (reader->sampleRate * 2.0);
    const int length = (int) jmin ((int64) limit, reader->lengthInSamples);
    AudioBuffer<float> ir (jmin (2, (int) reader->numChannels), length);
    if (! reader->read (&ir, 0, length, 0, true, true)) return "This file could not be read.";
    if (reader->lengthInSamples > limit)
        ir.applyGainRamp (length - length / 8, length / 8, 1.0f, 0.0f);

    for (int c = 0; c < ir.getNumChannels(); ++c)
        for (int i = 0; i < length; ++i)
            if (! std::isfinite (ir.getSample (c, i))) return "This file has damaged samples.";

    const float gain = matchingGain (ir, reader->sampleRate);
    if (gain <= 0.0f) return "This file is silent.";
    ir.applyGain (gain);

    // No trimming: the time between microphones is part of the sound.
    const bool isStereo = ir.getNumChannels() > 1;
    conv.loadImpulseResponse (std::move (ir), reader->sampleRate,
                              isStereo ? dsp::Convolution::Stereo::yes : dsp::Convolution::Stereo::no,
                              dsp::Convolution::Trim::no, dsp::Convolution::Normalise::no);
    loaded = true;
    return {};
}

void IrSlot::process (const AudioBuffer<float>& in, AudioBuffer<float>& out, int samples, const Settings& s)
{
    const bool active = loaded.load() && s.on;
    const float g = active ? Decibels::decibelsToGain (s.level) * (s.phase ? -1.0f : 1.0f) : 0.0f;
    const float p = s.pan / 100.0f;
    gainL.setTargetValue (g * jmin (1.0f, 1.0f - p));
    gainR.setTargetValue (g * jmin (1.0f, 1.0f + p));

    // Sound takes about 29 microseconds per centimetre: this is what makes two microphones interact.
    const float travelSamples = (float) (jmax (0.0f, s.distance - neutralDistance) / 34300.0 * fs);

    if (! active && ! gainL.isSmoothing() && ! gainR.isSmoothing())
    {
        idle = true;
        return;
    }
    if (idle)
    {
        idle = false;
        conv.reset();
        travel.reset();
        for (auto* f : { &axis, &body, &proximity, &air }) f->reset();
        delay.setCurrentAndTargetValue (travelSamples);
        pos.setCurrentAndTargetValue (s.position);
        dist.setCurrentAndTargetValue (s.distance);
    }
    delay.setTargetValue (travelSamples);
    pos.setTargetValue (s.position);
    dist.setTargetValue (s.distance);

    for (int c = 0; c < 2; ++c) work.copyFrom (c, 0, in, c, 0, samples);
    dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), 2, (size_t) samples);
    conv.process (dsp::ProcessContextReplacing<float> (block));

    auto* l = work.getWritePointer (0);
    auto* r = work.getWritePointer (1);
    auto* ol = out.getWritePointer (0);
    auto* orr = out.getWritePointer (1);

    for (int start = 0; start < samples; start += 32)
    {
        const int n = jmin (32, samples - start);
        const float off = (pos.skip (n) - neutralPosition) * 2.0f;      // -1 centre of the cone, +1 edge
        const float far = dist.skip (n) - neutralDistance;              // cm beyond the neutral point

        // Centre of the cone is brighter, the edge darker and fuller. Moving away loses the proximity bass.
        axis.c      = Biquad::shelf (fs, 3000.0, -7.0 * off, true);
        body.c      = Biquad::peak (fs, 420.0, 0.8, 2.0 * off);
        proximity.c = Biquad::shelf (fs, 160.0, -2.0 * std::log2 ((far + 6.0) / 6.0), false);
        air.c       = Biquad::shelf (fs, 8000.0, -3.0 * jmax (0.0f, far) / 58.0, true);

        for (int i = start; i < start + n; ++i)
        {
            float x[2] { l[i], r[i] };
            for (int c = 0; c < 2; ++c)
                x[c] = air.process (c, proximity.process (c, body.process (c, axis.process (c, x[c]))));
            travel.write (x[0], x[1]);
            const float d = delay.getNextValue();
            ol[i]  += travel.read (0, d) * gainL.getNextValue();
            orr[i] += travel.read (1, d) * gainR.getNextValue();
            travel.advance();
        }
    }
}
