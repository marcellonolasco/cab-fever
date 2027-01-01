// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"

// One microphone: a mono or stereo impulse response plus Position, Distance, Level, Pan and Phase.
class IrSlot
{
public:
    explicit IrSlot (juce::dsp::ConvolutionMessageQueue& q) : conv (juce::dsp::Convolution::Latency { 0 }, q) {}

    struct Settings { float position, distance, level, pan; bool phase, on; };

    void prepare (double sampleRate, int maxBlock);
    juce::String load (const juce::File&);
    void clear() { loaded = false; }

    bool isLoaded() const { return loaded.load(); }

    // Adds this microphone to "out". "in" is not changed. Always two channels.
    void process (const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& out, int samples, const Settings&);

private:
    juce::dsp::Convolution conv;
    std::atomic<bool> loaded { false };
    juce::AudioBuffer<float> work;
    DelayLine travel;
    Biquad axis, body, proximity, air;
    juce::SmoothedValue<float> gainL, gainR, delay, pos, dist;
    double fs = 48000.0;
    bool idle = true;
};
