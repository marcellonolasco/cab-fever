// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "IrSlot.h"
#include "NamSlot.h"
#include "Params.h"

class CabFeverProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    enum Slot { irA = 0, irB = 1, nam = 2, numSlots = 3 };

    CabFeverProcessor();
    ~CabFeverProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Files. A change message is sent whenever something here changes.
    juce::String loadFile (Slot, const juce::File&);          // empty when it worked, else the reason
    void clearFile (Slot);
    juce::File getFile (Slot) const;
    bool isLoaded (Slot) const;
    juce::Array<juce::File> filesBeside (Slot) const;         // the folder of the current file, sorted
    void stepFile (Slot, int direction);
    static juce::String extensionsFor (Slot s) { return s == nam ? "*.nam" : "*.wav;*.aif;*.aiff;*.flac"; }

    // Presets
    static juce::File presetFolder();
    juce::StringArray presetNames() const;                    // "Default" first
    juce::String currentPreset() const;
    void loadPreset (const juce::String&);
    bool savePreset (const juce::String&);
    void stepPreset (int direction);

    float takePeak (bool output) { return (output ? peakOut : peakIn).exchange (0.0f); }

    juce::AudioProcessorValueTreeState params;
    std::atomic<int> zoomPercent { 100 };

private:
    void processChunk (float* const* data, int samples);
    void restore (const juce::XmlElement&);
    std::unique_ptr<juce::XmlElement> describe();
    float value (const std::atomic<float>* p) const { return p->load (std::memory_order_relaxed); }

    juce::dsp::ConvolutionMessageQueue queue;
    IrSlot mics[2] { IrSlot (queue), IrSlot (queue) };
    NamSlot amp;
    Room room;
    Biquad hpf, lpf, low, mid, high;
    DelayLine bypassDelay;
    juce::AudioBuffer<float> io, mix, dryNam;

    struct MicParams { std::atomic<float>*position, *distance, *level, *pan, *phase, *on; } micParams[2] {};
    std::atomic<float>*pInput, *pOutput, *pStereo, *pNamOn, *pNamGain, *pNamLevel, *pHpf, *pLpf, *pLow, *pMid, *pHigh, *pRoom, *pCab;
    juce::SmoothedValue<float> sIn, sOut, sNamIn, sNamMix, sNamOut, sDry, sRoom, sCab, sMono;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> sHpf, sLpf;
    juce::SmoothedValue<float> sLow, sMid, sHigh;
    double fs = 48000.0;
    int maxBlock = 512;
    bool twoModels = false;   // audio thread only: the two sides differ, so NAM runs once per side

    std::atomic<float> peakIn { 0.0f }, peakOut { 0.0f };
    mutable juce::CriticalSection infoLock;
    juce::File files[numSlots];
    juce::String preset { "Default" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CabFeverProcessor)
};
