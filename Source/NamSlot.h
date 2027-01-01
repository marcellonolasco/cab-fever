// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>

// Plays a .nam capture (Architecture 1 and Architecture 2) with the official NeuralAmpModelerCore engine.
// Loading happens outside the audio thread; the finished model is handed over without blocking it.
class NamSlot
{
public:
    NamSlot();
    ~NamSlot();

    void prepare (double sampleRate, int maxBlock);

    // Returns an empty string when it worked, or the reason why it did not.
    juce::String load (const juce::File&);
    void clear();

    bool isLoaded() const { return loaded.load(); }
    int getLatency() const { return latency.load(); }

    // Audio thread. Processes one or two channels in place; each channel has its own copy of the model.
    // Returns false when there is no model and the buffer was left alone.
    bool process (float* const* data, int channels, int samples);

private:
    struct Model;
    std::unique_ptr<Model> active, pending, retired;
    bool havePending = false;
    juce::SpinLock swapLock;
    juce::CriticalSection loadLock;
    std::atomic<bool> loaded { false };
    std::atomic<int> latency { 0 };
    double fs = 48000.0;
    int block = 512;
    float fade = 1.0f;

    void install (std::unique_ptr<Model>);
    JUCE_DECLARE_NON_COPYABLE (NamSlot)
};
