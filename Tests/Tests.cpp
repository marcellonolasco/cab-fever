// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
// Checks the audio path of the plugin and, with --shot <file>, saves a picture of its window.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Resampler.h"
#include <iostream>
#include <thread>

using namespace juce;

static int failures = 0;
static void check (bool ok, const String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

static File tmp() { auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("cabfever-tests"); f.createDirectory(); return f; }

static File writeWav (const String& name, double rate, std::vector<std::vector<float>> ch)
{
    auto f = tmp().getChildFile (name + ".wav");
    f.deleteFile();
    AudioBuffer<float> b ((int) ch.size(), (int) ch[0].size());
    for (int c = 0; c < b.getNumChannels(); ++c) b.copyFrom (c, 0, ch[(size_t) c].data(), b.getNumSamples());
    std::unique_ptr<OutputStream> os = f.createOutputStream();
    auto w = WavAudioFormat().createWriterFor (os, AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (b.getNumChannels()).withBitsPerSample (24));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

static void set (CabFeverProcessor& p, const String& id, float v)
{
    auto* q = p.params.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

// Everything that colours the sound off, so what is left is the thing under test.
static void neutral (CabFeverProcessor& p)
{
    set (p, ID::hpf, 20); set (p, ID::lpf, 20000); set (p, ID::room, 0);
}

static AudioBuffer<float> run (CabFeverProcessor& p, const AudioBuffer<float>& in, int block)
{
    AudioBuffer<float> out (in);
    MidiBuffer midi;
    for (int s = 0; s < in.getNumSamples(); s += block)
    {
        const int n = jmin (block, in.getNumSamples() - s);
        float* ptr[2] { out.getWritePointer (0, s), out.getWritePointer (1, s) };
        AudioBuffer<float> b (ptr, 2, n);
        p.processBlock (b, midi);
    }
    return out;
}

static AudioBuffer<float> sine (double rate, double f, double seconds, float amp = 0.25f)
{
    AudioBuffer<float> b (2, (int) (rate * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
        for (int c = 0; c < 2; ++c) b.setSample (c, i, amp * (float) std::sin (MathConstants<double>::twoPi * f * i / rate));
    return b;
}
static AudioBuffer<float> noise (int n, int64 seed, float amp = 0.2f)
{
    Random r (seed);
    AudioBuffer<float> b (2, n);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, amp * (r.nextFloat() * 2 - 1));
    return b;
}
static float rms (const AudioBuffer<float>& b, int c) { const int n = b.getNumSamples(); return b.getRMSLevel (c, n / 2, n / 2); }
static float dB (float v) { return Decibels::gainToDecibels (v, -200.0f); }
static float worst (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from, int delay = 0)
{
    float w = 0;
    for (int c = 0; c < 2; ++c)
        for (int i = from; i < a.getNumSamples() - delay; ++i) w = jmax (w, std::abs (a.getSample (c, i) - b.getSample (c, i + delay)));
    return w;
}
static bool finite (const AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}
static void settle() { Thread::sleep (250); }    // the convolution swaps IRs on its own thread

static std::vector<float> delta (int n, int at, float v) { std::vector<float> d ((size_t) n, 0.0f); d[(size_t) at] = v; return d; }

static void testResampler()
{
    std::cout << "Sample rate conversion" << std::endl;
    for (double host : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        float w = 0; bool ok = true;
        RateAdapter a;
        a.prepare (host, 48000.0, 512);
        Random r (1);
        const int total = (int) host * 3;
        std::vector<float> x ((size_t) total), y;
        for (int i = 0; i < total; ++i) x[(size_t) i] = (float) std::sin (MathConstants<double>::twoPi * 3000.0 * i / host);
        y = x;
        for (int s = 0; s < total;) { const int n = jmin (total - s, 1 + r.nextInt (512)); a.process (y.data() + s, n, [] (float*, int) {}); s += n; }
        const int L = a.getLatency();
        for (int i = L + 2000; i < total; ++i) w = jmax (w, std::abs (y[(size_t) i] - x[(size_t) (i - L)]));
        ok = w < 0.001f;
        check (ok, String (host) + " Hz and back: latency " + String (L) + " samples, error " + String (dB (w), 1) + " dB");
    }
    RateAdapter a; a.prepare (96000.0, 48000.0, 512);
    std::vector<float> x (96000);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) std::sin (MathConstants<double>::twoPi * 30000.0 * (double) i / 96000.0);
    for (int s = 0; s + 512 <= 96000; s += 512) a.process (x.data() + s, 512, [] (float*, int) {});
    float w = 0; for (size_t i = 48000; i < 95000; ++i) w = jmax (w, std::abs (x[i]));
    check (w < 0.001f, "no aliasing from 30 kHz: " + String (dB (w), 1) + " dB");
}

static void testIr()
{
    std::cout << "Impulse responses" << std::endl;
    const auto in = noise (48000, 7);
    {
        CabFeverProcessor p; neutral (p); p.prepareToPlay (48000, 256);
        check (worst (in, run (p, in, 256), 0) < 1e-5f, "nothing loaded: the signal passes unchanged");
    }
    const auto unit = writeWav ("unit", 48000, { delta (512, 0, 0.5f) });
    {
        CabFeverProcessor p; neutral (p);
        check (p.loadFile (CabFeverProcessor::irA, unit).isEmpty() && p.loadFile (CabFeverProcessor::irB, unit).isEmpty(), "two mono IRs load");
        p.prepareToPlay (48000, 256);
        run (p, in, 256); settle(); run (p, in, 256);
        const auto out = run (p, in, 256);
        check (worst (in, out, 4096) < 1e-3f, "one-sample IR, A left and B right, neutral knobs: output equals input (" + String (dB (worst (in, out, 4096)), 1) + " dB)");

        set (p, ID::mic (ID::phase, 1), 1);
        run (p, in, 256);
        const auto inv = run (p, in, 256);
        float w = 0; for (int i = 4096; i < 48000; ++i) w = jmax (w, std::abs (inv.getSample (1, i) + in.getSample (1, i)));
        check (w < 1e-3f, "Phase B inverts only the right side");

        set (p, ID::mic (ID::on, 1), 0);
        run (p, in, 256);
        const auto onlyA = run (p, in, 256);
        check (rms (onlyA, 1) < 1e-5f && rms (onlyA, 0) > 0.05f, "B off: right side silent, left side playing");
        set (p, ID::mic (ID::on, 0), 0);
        run (p, in, 256);
        check (worst (in, run (p, in, 256), 0) < 1e-4f, "both off: the signal passes unchanged");
    }
    {
        CabFeverProcessor p; neutral (p);
        const auto st = writeWav ("stereo", 48000, { delta (512, 0, 0.5f), delta (512, 100, 0.25f) });
        check (p.loadFile (CabFeverProcessor::irA, st).isEmpty(), "stereo IR loads");
        set (p, ID::mic (ID::pan, 0), 0);
        p.prepareToPlay (48000, 128);
        run (p, in, 128); settle(); run (p, in, 128);
        const auto out = run (p, in, 128);
        float w = 0; for (int i = 4096; i < 48000; ++i) w = jmax (w, std::abs (out.getSample (1, i) - 0.5f * in.getSample (1, i - 100)));
        check (w < 2e-3f, "stereo IR keeps its own right channel (half level, 100 samples later)");
    }
    {
        // A decaying, filtered noise stands in for a cabinet; its level must not depend on the host's rate.
        std::vector<float> cab (9600); Random r (3); float z = 0;
        for (size_t i = 0; i < cab.size(); ++i) { z += 0.35f * ((r.nextFloat() * 2 - 1) - z); cab[i] = z * std::exp (-(float) i / 400.0f) * 0.6f; }
        const auto f = writeWav ("cab", 48000, { cab });
        float ref = 0;
        for (double rate : { 48000.0, 44100.0, 96000.0, 192000.0 })
        {
            CabFeverProcessor p; neutral (p); p.loadFile (CabFeverProcessor::irA, f); set (p, ID::mic (ID::pan, 0), 0);
            p.prepareToPlay (rate, 512);
            const auto s = sine (rate, 1000, 0.5);
            run (p, s, 512); settle(); run (p, s, 512);
            const float l = dB (rms (run (p, s, 512), 0));
            if (ref == 0) ref = l;
            check (std::abs (l - ref) < 0.5f, "IR level at " + String (rate) + " Hz: " + String (l, 2) + " dB");
        }
    }
    CabFeverProcessor p;
    const auto bad = tmp().getChildFile ("bad.wav"); bad.replaceWithText ("not audio");
    check (p.loadFile (CabFeverProcessor::irA, bad).isNotEmpty() && ! p.isLoaded (CabFeverProcessor::irA), "a broken .wav is refused with a message");
    check (p.loadFile (CabFeverProcessor::irA, writeWav ("silent", 48000, { std::vector<float> (100, 0.0f) })).isNotEmpty(), "a silent .wav is refused");
}

static void testNam()
{
    std::cout << "NAM" << std::endl;
    const File models (CABFEVER_MODELS);
    for (auto* name : { "A2", "wavenet_a1_standard", "my_model", "lstm", "slimmable_container", "wavenet_a2_feature_test" })
        for (double rate : { 48000.0, 44100.0, 96000.0 })
        {
            CabFeverProcessor p; neutral (p);
            p.prepareToPlay (rate, 256);
            const auto error = p.loadFile (CabFeverProcessor::nam, models.getChildFile (String (name) + ".nam"));
            const auto in = sine (rate, 220, 1.0, 0.1f);
            run (p, in, 256);
            const auto out = run (p, in, 256);
            const float l = dB (rms (out, 0));
            check (error.isEmpty() && finite (out) && l > -70.0f && l < (String (name).contains ("feature_test") ? 30.0f : 12.0f) && worst (in, out, 2000) > 1e-3f,
                   String (name) + " at " + String (rate) + " Hz: " + String (l, 1) + " dB, latency " + String (p.getLatencySamples()) + " " + error);
        }
    {
        // The same capture must sound the same at every host rate: compare harmonics' total level.
        float ref = 0; bool same = true; String s;
        for (double rate : { 48000.0, 44100.0, 88200.0, 96000.0 })
        {
            CabFeverProcessor p; neutral (p); p.prepareToPlay (rate, 333); p.loadFile (CabFeverProcessor::nam, models.getChildFile ("A2.nam"));
            const auto in = sine (rate, 220, 1.0, 0.1f); run (p, in, 333);
            const float l = dB (rms (run (p, in, 333), 0)); if (ref == 0) ref = l;
            same = same && std::abs (l - ref) < 0.2f; s << String (l, 2) << "  ";
        }
        check (same, "A2 level at 48 / 44.1 / 88.2 / 96 kHz: " + s);
    }
    {
        CabFeverProcessor p; neutral (p); p.prepareToPlay (44100, 256); p.loadFile (CabFeverProcessor::nam, models.getChildFile ("A2.nam"));
        set (p, ID::namOn, 0);
        const auto in = noise (44100, 5); run (p, in, 256);
        const auto out = run (p, in, 256);
        check (worst (in, out, 3000, p.getLatencySamples()) < 1e-4f, "NAM off: same signal, delayed exactly by the reported latency");
        p.clearFile (CabFeverProcessor::nam);
        run (p, in, 256);
        check (p.getLatencySamples() == 0 && worst (in, run (p, in, 256), 0) < 1e-4f, "model cleared: no latency, signal unchanged");
    }
    CabFeverProcessor p; p.prepareToPlay (48000, 256);
    const auto bad = tmp().getChildFile ("bad.nam"); bad.replaceWithText ("{ \"version\": \"0.5.0\" }");
    check (p.loadFile (CabFeverProcessor::nam, bad).isNotEmpty(), "a broken .nam is refused: " + p.loadFile (CabFeverProcessor::nam, bad).substring (0, 80));
    p.loadFile (CabFeverProcessor::nam, models.getChildFile ("A2.nam"));
    for (bool st : { false, true })
    {
        set (p, ID::stereo, st ? 1.0f : 0.0f);
        const auto in = noise (48000 * 4, 9); run (p, sine (48000, 200, 0.5), 256);
        const auto t = Time::getMillisecondCounterHiRes(); run (p, in, 256);
        std::cout << "  info  A2 CPU on this machine, " << (st ? "stereo" : "mono") << ": " << String ((Time::getMillisecondCounterHiRes() - t) / 40.0, 1) << " % of real time" << std::endl;
    }
}

static void testState()
{
    std::cout << "Sessions, presets and robustness" << std::endl;
    const File models (CABFEVER_MODELS);
    const auto ir = writeWav ("unit", 48000, { delta (512, 0, 0.5f) });
    MemoryBlock data;
    {
        CabFeverProcessor p; p.prepareToPlay (48000, 256);
        p.loadFile (CabFeverProcessor::irB, ir); p.loadFile (CabFeverProcessor::nam, models.getChildFile ("A2.nam"));
        set (p, ID::mic (ID::dist, 0), 33); set (p, ID::lpf, 7000); p.zoomPercent = 125;
        p.getStateInformation (data);
    }
    CabFeverProcessor p;
    p.setStateInformation (data.getData(), (int) data.getSize());
    check (p.isLoaded (CabFeverProcessor::irB) && ! p.isLoaded (CabFeverProcessor::irA) && p.isLoaded (CabFeverProcessor::nam)
           && std::abs (p.params.getRawParameterValue (ID::mic (ID::dist, 0))->load() - 33) < 0.01f
           && std::abs (p.params.getRawParameterValue (ID::lpf)->load() - 7000) < 2 && p.zoomPercent == 125, "a saved session comes back: files, knobs and window size");
    p.prepareToPlay (48000, 256);
    check (finite (run (p, noise (48000, 2), 256)), "and plays");
    {
        std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
        check (e->getWidth() == 1400 && e->getHeight() == 1000, "the window opens at the saved size");
        CabFeverProcessor fresh; e.reset (fresh.createEditor());
        check (e->getWidth() == 1120 && e->getHeight() == 800, "a new one opens at 1120 x 800");
        e.reset();
    }
    ir.deleteFile();
    CabFeverProcessor q; q.setStateInformation (data.getData(), (int) data.getSize());
    check (! q.isLoaded (CabFeverProcessor::irB) && q.getFile (CabFeverProcessor::irB) == ir, "a missing IR is remembered by name");
    q.setStateInformation ("rubbish", 7);

    check (p.savePreset ("Cab Fever test preset") && p.presetNames().contains ("Cab Fever test preset"), "preset saved");
    p.loadPreset ("Default");
    check (! p.isLoaded (CabFeverProcessor::nam) && std::abs (p.params.getRawParameterValue (ID::lpf)->load() - 14000) < 2, "Default is empty");
    p.loadPreset ("Cab Fever test preset");
    check (p.isLoaded (CabFeverProcessor::nam) && std::abs (p.params.getRawParameterValue (ID::lpf)->load() - 7000) < 2, "preset recalled");
    CabFeverProcessor::presetFolder().getChildFile ("Cab Fever test preset.xml").deleteFile();

    // Loading and turning everything while audio runs, with odd block sizes.
    CabFeverProcessor r; r.prepareToPlay (44100, 300);
    const auto cab = writeWav ("unit", 48000, { delta (512, 0, 0.5f) });
    std::atomic<bool> stop { false }, good { true }, sane { true };
    std::thread audio ([&]
    {
        Random rnd (4); const auto in = noise (2000, 3); MidiBuffer m;
        while (! stop)
        {
            const int n = rnd.nextInt (2000);           // also 0, and more than was announced
            AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, c, 0, n);
            r.processBlock (b, m);
            if (! finite (b)) good = false;
            if (b.getMagnitude (0, n) > 100.0f) sane = false;
        }
    });
    Random rnd (8);
    for (int i = 0; i < 60; ++i)
    {
        for (auto* param : r.getParameters())
        {
            // Six gain stages at +24 dB would be loud without being wrong, so those stay low here.
            const bool isGain = param->getLabel().isEmpty() && (param->getName (64).contains ("Level") || param->getName (64).contains ("Gain") || param->getName (64).contains ("put"));
            param->setValueNotifyingHost (isGain && param->getName (64) != "Stereo Input" ? 0.45f + 0.1f * rnd.nextFloat() : rnd.nextFloat());
        }
        r.loadFile (CabFeverProcessor::nam, models.getChildFile (i % 2 ? "A2.nam" : "lstm.nam"));
        r.loadFile (i % 3 ? CabFeverProcessor::irA : CabFeverProcessor::irB, cab);
        if (i % 7 == 0) r.clearFile (CabFeverProcessor::nam);
        Thread::sleep (15);
    }
    stop = true; audio.join();
    check (sane, "no bursts of level while everything changes");
    r.loadPreset ("Default");
    const auto quiet = noise (44100, 6); run (r, quiet, 300);
    check (run (r, quiet, 300).getMagnitude (0, 44100) < 1.0f, "back to normal afterwards");
    check (good, "60 rounds of random knobs and file changes with audio running");
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const ArgumentList args (argc, argv);
    if (args.containsOption ("--shot"))
    {
        const File models (CABFEVER_MODELS);
        for (int full = 0; full < 2; ++full)
        {
            CabFeverProcessor p; p.prepareToPlay (48000, 256);
            if (full)
            {
                p.loadFile (CabFeverProcessor::irA, writeWav ("4x12 V30 close", 48000, { delta (512, 0, 0.5f) }));
                p.loadFile (CabFeverProcessor::irB, writeWav ("4x12 Greenback ribbon long name", 48000, { delta (512, 0, 0.5f) }));
                p.loadFile (CabFeverProcessor::nam, models.getChildFile ("A2.nam"));
                set (p, ID::mic (ID::dist, 1), 30); set (p, ID::mic (ID::pos, 1), 0.8f);
                run (p, noise (48000, 1), 256);
            }
            std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
            const auto img = e->createComponentSnapshot (e->getLocalBounds(), true, full ? 1.0f : 2.0f);
            const File f (args.getValueForOption ("--shot") + (full ? "-loaded.png" : "-empty.png"));
            f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
        }
        return 0;
    }
    testResampler(); testIr(); testNam(); testState();
    std::cout << (failures == 0 ? "All tests passed" : String (failures) + " FAILED") << std::endl;
    return failures;
}
