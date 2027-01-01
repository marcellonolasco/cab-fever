// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PluginProcessor.h"
#include "Widgets.h"

class CabFeverEditor : public juce::AudioProcessorEditor,
                    public juce::FileDragAndDropTarget,
                    private juce::ChangeListener,
                    private juce::Timer
{
public:
    explicit CabFeverEditor (CabFeverProcessor&);
    ~CabFeverEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragMove (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    static constexpr int W = 1120, H = 800;
    using Slot = CabFeverProcessor::Slot;

    // Everything lives on a fixed 1120 x 800 canvas that is scaled to the window.
    struct Canvas : juce::Component
    {
        explicit Canvas (CabFeverEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintCanvas (g); }
        void paintOverChildren (juce::Graphics&) override;
        CabFeverEditor& owner;
    };

    void paintCanvas (juce::Graphics&);
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
    void updateDimming();

    void open (Slot);
    void load (Slot, const juce::File&);
    void slotMenu (Slot, juce::Component&);
    void presetMenu (juce::Component&);
    void savePreset();
    void settingsMenu();
    int dropTarget (const juce::StringArray&, int x) const;

    CabFeverProcessor& proc;
    CabFeverLookAndFeel look;
    juce::Image background;
    Canvas canvas { *this };
    juce::TooltipWindow tips { this, 800 };

    Meter meterIn, meterOut;
    Picker presets { "preset", 14.0f }, slots[3] { { "IR A", 12.5f }, { "IR B", 12.5f }, { "NAM model", 12.5f } };
    IconButton save { "Save preset", IconButton::save };
    Switch namSwitch, phaseA, onA, phaseB, onB;
    WordButton loadNam { "Load .nam", 12.5f, Look::medium, 0.0f, juce::Colour (0xfff3c06a), true };
    WordButton loadA { "Load your IR (.wav)", 12.5f, Look::medium, 0.0f, juce::Colour (0xffd8cdb6) };
    WordButton loadB { "Load your IR (.wav)", 12.5f, Look::medium, 0.0f, juce::Colour (0xffd8cdb6) };
    WordButton mono { "MONO", 11.0f, Look::medium, 0.6f, Look::dim }, stereo { "STEREO", 11.0f, Look::medium, 0.6f, Look::dim };
    WordButton settings { "SETTINGS", 11.0f, Look::medium, 0.6f, juce::Colour (0xffb5ab97) };
    juce::OwnedArray<Knob> knobs;
    juce::Array<Knob*> micKnobs[2], namKnobs;
    MicMarker markerA, markerB;
    juce::ParameterAttachment stereoChoice;

    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::AlertWindow> dialog;
    int dropSlot = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CabFeverEditor)
};
