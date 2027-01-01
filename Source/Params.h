// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Every knob and switch of the plugin. The defaults are the values of the approved layout.
namespace ID
{
    inline constexpr auto input = "input", output = "output", stereo = "stereo";
    inline constexpr auto namOn = "namOn", namGain = "namGain", namLevel = "namLevel";
    inline constexpr auto hpf = "hpf", lpf = "lpf", low = "low", mid = "mid", high = "high";
    inline constexpr auto room = "room", cabLevel = "cabLevel";

    // Per microphone: add "A" or "B".
    inline juce::String mic (const char* name, int side) { return juce::String (name) + (side == 0 ? "A" : "B"); }
    inline constexpr auto pos = "pos", dist = "dist", level = "level", pan = "pan", phase = "phase", on = "on";
}

// Position and Distance leave the IR untouched at these two values.
inline constexpr float neutralPosition = 0.5f, neutralDistance = 2.0f;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
