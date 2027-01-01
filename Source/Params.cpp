// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#include "Params.h"

using namespace juce;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto add = [&] (const String& id, const String& name, NormalisableRange<float> range, float def,
                    std::function<String (float)> text, std::function<float (const String&)> value = {})
    {
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes()
                .withStringFromValueFunction ([text] (float v, int) { return text (v); })
                .withValueFromStringFunction (value ? value : [] (const String& s) { return s.getFloatValue(); })));
    };

    auto db  = [] (float v) { return String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; };
    auto two = [] (float v) { return String (v, 2); };
    auto cm  = [] (float v) { return String (roundToInt (v)) + " cm"; };
    auto pct = [] (float v) { return String (roundToInt (v)) + " %"; };
    auto hz  = [] (float v) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; };
    auto hzIn = [] (const String& s) { auto v = s.getFloatValue(); return s.containsIgnoreCase ("k") ? v * 1000.0f : v; };
    auto pan = [] (float v)
    {
        const auto n = roundToInt (std::abs (v));
        return n == 0 ? String ("C") : String (n) + (v < 0 ? " L" : " R");
    };
    auto panIn = [] (const String& s) { auto v = std::abs (s.getFloatValue()); return s.containsIgnoreCase ("L") || s.startsWith ("-") ? -v : v; };

    const NormalisableRange<float> gain (-24.0f, 24.0f, 0.1f), eq (-12.0f, 12.0f, 0.1f);
    auto logRange = [] (float lo, float hi)
    {
        return NormalisableRange<float> (lo, hi,
            [] (float a, float b, float n) { return a * std::pow (b / a, n); },
            [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
            [] (float a, float b, float v) { return jlimit (a, b, std::round (v)); });
    };

    add (ID::input, "Input", gain, 0.0f, db);
    add (ID::output, "Output", gain, 0.0f, db);
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::stereo, 1 }, "Stereo Input", true));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::namOn, 1 }, "NAM On", true));
    add (ID::namGain, "NAM Gain", gain, 0.0f, db);
    add (ID::namLevel, "NAM Level", gain, 0.0f, db);

    for (int s = 0; s < 2; ++s)
    {
        const String n = s == 0 ? "Mic A " : "Mic B ";
        add (ID::mic (ID::pos, s), n + "Position", { 0.0f, 1.0f, 0.01f }, neutralPosition, two);
        add (ID::mic (ID::dist, s), n + "Distance", { 0.0f, 60.0f, 1.0f }, neutralDistance, cm);
        add (ID::mic (ID::level, s), n + "Level", gain, 0.0f, db);
        add (ID::mic (ID::pan, s), n + "Pan", { -100.0f, 100.0f, 1.0f }, s == 0 ? -100.0f : 100.0f, pan, panIn);
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::mic (ID::phase, s), 1 }, n + "Phase", false));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ID::mic (ID::on, s), 1 }, n + "On", true));
    }

    add (ID::hpf, "HPF", logRange (20.0f, 400.0f), 60.0f, hz, hzIn);
    add (ID::lpf, "LPF", logRange (1000.0f, 20000.0f), 14000.0f, hz, hzIn);
    add (ID::low, "Low", eq, 0.0f, db);
    add (ID::mid, "Mid", eq, 0.0f, db);
    add (ID::high, "High", eq, 0.0f, db);
    add (ID::room, "Room", { 0.0f, 100.0f, 1.0f }, 12.0f, pct);
    add (ID::cabLevel, "Cab Level", gain, 0.0f, db);
    return layout;
}
