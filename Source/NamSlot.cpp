// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#include "NamSlot.h"
#include <NAM/container.h>
#include <NAM/convnet.h>
#include <NAM/get_dsp.h>
#include <NAM/linear.h>
#include <NAM/lstm.h>
#include <NAM/model_config.h>
#include <NAM/sequential.h>
#include <NAM/wavenet/model.h>
#include "Resampler.h"
#include <mutex>

// The engine registers each architecture from a static object in that architecture's source file. Linkers drop those
// objects when the code comes from a static library, so the ones that are missing are registered here.
static void registerArchitectures()
{
    static std::once_flag once;
    std::call_once (once, []
    {
        auto& registry = nam::ConfigParserRegistry::instance();
        auto add = [&registry] (const char* name, nam::ConfigParserFunction create)
        {
            if (! registry.has (name)) registry.registerParser (name, std::move (create));
        };
        add ("SlimmableContainer", nam::container::create_config);
        add ("WaveNet", nam::wavenet::create_config);
        add ("LSTM", nam::lstm::create_config);
        add ("ConvNet", nam::convnet::create_config);
        add ("Linear", nam::linear::create_config);
        add ("Sequential", nam::sequential::create_config);
    });
}

struct NamSlot::Model
{
    std::unique_ptr<nam::DSP> dsp[2];
    std::unique_ptr<RateAdapter> adapter[2];      // only when the host and the capture run at different rates
    std::vector<float> out;
    double modelRate = 48000.0;
    float gain = 1.0f;

    void prepare (double hostRate, int blockSize)
    {
        const bool convert = std::abs (hostRate - modelRate) > 0.5;
        const int inner = convert ? RateAdapter::innerSize (hostRate, modelRate, blockSize) : blockSize;
        out.assign ((size_t) inner, 0.0f);

        for (int c = 0; c < 2; ++c)
        {
            dsp[c]->ResetAndPrewarm (modelRate, inner);
            adapter[c].reset();
            if (convert)
            {
                adapter[c] = std::make_unique<RateAdapter>();
                adapter[c]->prepare (hostRate, modelRate, blockSize);
            }
        }
    }
    int latency() const { return adapter[0] != nullptr ? adapter[0]->getLatency() : 0; }

    void process (int c, float* data, int n)
    {
        auto run = [this, c] (float* x, int k)
        {
            float* y = out.data();
            dsp[c]->process (&x, &y, k);
            for (int i = 0; i < k; ++i) x[i] = std::isfinite (y[i]) ? y[i] * gain : 0.0f;
        };
        if (adapter[c] != nullptr) adapter[c]->process (data, n, run);
        else                       run (data, n);
    }
};

NamSlot::NamSlot()  { registerArchitectures(); }
NamSlot::~NamSlot() = default;

void NamSlot::prepare (double sampleRate, int maxBlock)
{
    const juce::ScopedLock sl (loadLock);
    const juce::SpinLock::ScopedLockType lock (swapLock);
    const bool changed = ! juce::approximatelyEqual (fs, sampleRate) || block != maxBlock;
    fs = sampleRate;
    block = maxBlock;

    if (havePending)
    {
        active = std::move (pending);
        havePending = false;
    }
    if (active != nullptr)
    {
        if (changed) active->prepare (fs, block);
        latency = active->latency();
    }
    retired.reset();
    fade = 1.0f;
}

juce::String NamSlot::load (const juce::File& file)
{
    const juce::ScopedLock sl (loadLock);
    try
    {
        auto m = std::make_unique<Model>();
       #if JUCE_WINDOWS
        const std::filesystem::path path (file.getFullPathName().toWideCharPointer());
       #else
        const std::filesystem::path path (file.getFullPathName().toStdString());
       #endif
        nam::DspLoadOptions options;
        options.prewarm = false;   // prepare() does it, at the right sample rate

        for (auto& d : m->dsp)
        {
            d = nam::get_dsp (path, options);
            if (d == nullptr || d->NumInputChannels() != 1 || d->NumOutputChannels() != 1)
                return "This model is not a mono amp or pedal capture.";
        }
        const auto rate = m->dsp[0]->GetExpectedSampleRate();
        m->modelRate = rate > 0 ? rate : 48000.0;   // very old files do not say; they were all 48 kHz

        // Same reference level as the official NAM player, so captures are equally loud.
        if (m->dsp[0]->HasLoudness())
            m->gain = juce::Decibels::decibelsToGain ((float) (-18.0 - m->dsp[0]->GetLoudness()));

        m->prepare (fs, block);
        install (std::move (m));
        return {};
    }
    catch (const std::exception& e) { return juce::String (e.what()).substring (0, 300); }
    catch (...)                     { return "Unknown error."; }
}

void NamSlot::clear()
{
    const juce::ScopedLock sl (loadLock);
    install (nullptr);
}

void NamSlot::install (std::unique_ptr<Model> m)
{
    std::unique_ptr<Model> a, b;   // freed here, after the lock is gone and never on the audio thread
    loaded = m != nullptr;
    latency = m != nullptr ? m->latency() : 0;
    const juce::SpinLock::ScopedLockType lock (swapLock);
    a = std::move (pending);
    b = std::move (retired);
    pending = std::move (m);
    havePending = true;
}

bool NamSlot::process (float* const* data, int channels, int samples)
{
    const juce::SpinLock::ScopedTryLockType lock (swapLock);
    bool fadeOut = false;
    if (lock.isLocked() && havePending)
    {
        // Fade the old model out over this block, then swap. Waits if the last one is still to be freed.
        if (active == nullptr || fade <= 0.0f)
        {
            if (retired == nullptr)
            {
                retired = std::move (active);
                active = std::move (pending);
                havePending = false;
                fade = 0.0f;
            }
        }
        else
            fadeOut = true;
    }

    if (active == nullptr)
        return false;

    for (int c = 0; c < channels; ++c)
        active->process (c, data[c], samples);

    const float target = fadeOut ? 0.0f : 1.0f;
    if (! juce::approximatelyEqual (fade, target))
    {
        const float step = (target - fade) / (float) samples;
        for (int i = 0; i < samples; ++i)
        {
            fade += step;
            for (int c = 0; c < channels; ++c) data[c][i] *= fade;
        }
        fade = target;
    }
    return true;
}
