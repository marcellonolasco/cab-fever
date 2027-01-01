// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static constexpr const char* slotNames[] { "irA", "irB", "nam" };
static constexpr int maxLatency = 4096;

CabFeverProcessor::CabFeverProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "CABFEVER", createParameterLayout())
{
    // The first builds had another maker's name: bring their presets along.
    const auto now = presetFolder(), before = now.getParentDirectory().getParentDirectory().getSiblingFile ("Cab Fever Audio")
                                                 .getChildFile (JucePlugin_Name).getChildFile ("Presets");
    if (! now.exists() && before.isDirectory()) before.copyDirectoryTo (now);

    auto p = [this] (const String& id) { auto* v = params.getRawParameterValue (id); jassert (v != nullptr); return v; };
    pInput = p (ID::input);     pOutput = p (ID::output);     pStereo = p (ID::stereo);
    pNamOn = p (ID::namOn);     pNamGain = p (ID::namGain);   pNamLevel = p (ID::namLevel);
    pHpf = p (ID::hpf);         pLpf = p (ID::lpf);           pLow = p (ID::low);
    pMid = p (ID::mid);         pHigh = p (ID::high);         pRoom = p (ID::room);     pCab = p (ID::cabLevel);
    for (int s = 0; s < 2; ++s)
        micParams[s] = { p (ID::mic (ID::pos, s)), p (ID::mic (ID::dist, s)), p (ID::mic (ID::level, s)),
                         p (ID::mic (ID::pan, s)), p (ID::mic (ID::phase, s)), p (ID::mic (ID::on, s)) };
}

bool CabFeverProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto mono = AudioChannelSet::mono(), stereo = AudioChannelSet::stereo();
    return (out == stereo && (in == stereo || in == mono)) || (out == mono && in == mono);
}

void CabFeverProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    maxBlock = jmax (32, samplesPerBlock);

    for (auto& m : mics) m.prepare (fs, maxBlock);
    amp.prepare (fs, maxBlock);
    room.prepare (fs);
    bypassDelay.prepare (maxLatency);
    for (auto* f : { &hpf, &lpf, &low, &mid, &high }) f->reset();
    for (auto* b : { &io, &mix, &dryNam }) b->setSize (2, maxBlock);

    auto gain = [this] (std::atomic<float>* p) { return Decibels::decibelsToGain (value (p)); };
    auto init = [this] (auto& s, float v, double seconds = 0.02) { s.reset (fs, seconds); s.setCurrentAndTargetValue (v); };
    init (sIn, gain (pInput));       init (sOut, gain (pOutput));
    init (sNamIn, gain (pNamGain));  init (sNamOut, gain (pNamLevel));
    init (sNamMix, value (pNamOn) > 0.5f ? 1.0f : 0.0f);
    const bool anyMic = (mics[0].isLoaded() && value (micParams[0].on) > 0.5f) || (mics[1].isLoaded() && value (micParams[1].on) > 0.5f);
    init (sDry, anyMic ? 0.0f : 1.0f);
    init (sRoom, value (pRoom) / 100.0f);
    init (sCab, gain (pCab));
    init (sMono, value (pStereo) > 0.5f ? 0.0f : 1.0f);
    init (sHpf, value (pHpf));       init (sLpf, value (pLpf));
    init (sLow, value (pLow));       init (sMid, value (pMid));       init (sHigh, value (pHigh));

    setLatencySamples (amp.getLatency());
}

void CabFeverProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const int ins = getMainBusNumInputChannels(), outs = getMainBusNumOutputChannels();
    if (ins == 0 || outs == 0 || io.getNumSamples() == 0) { buffer.clear(); return; }

    // Hosts may send more samples than they announced, so work in chunks of the prepared size.
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = jmin (maxBlock, total - start);
        io.copyFrom (0, 0, buffer, 0, start, n);
        io.copyFrom (1, 0, buffer, ins > 1 ? 1 : 0, start, n);

        processChunk (io.getArrayOfWritePointers(), n);

        if (outs > 1)
        {
            buffer.copyFrom (0, start, io, 0, 0, n);
            buffer.copyFrom (1, start, io, 1, 0, n);
        }
        else
        {
            buffer.copyFrom (0, start, io.getReadPointer (0), n, 0.5f);
            buffer.addFrom (0, start, io, 1, 0, n, 0.5f);
        }
    }
}

static void raise (std::atomic<float>& peak, float v)
{
    if (v > peak.load (std::memory_order_relaxed)) peak.store (v, std::memory_order_relaxed);
}

void CabFeverProcessor::processChunk (float* const* x, int n)
{
    auto gain = [this] (std::atomic<float>* p) { return Decibels::decibelsToGain (value (p)); };

    // 1. Input gain and mono / stereo
    const bool stereoIn = value (pStereo) > 0.5f;
    sIn.setTargetValue (gain (pInput));
    sMono.setTargetValue (stereoIn ? 0.0f : 1.0f);
    for (int i = 0; i < n; ++i)
    {
        const float g = sIn.getNextValue(), m = sMono.getNextValue();
        const float l = x[0][i] * g, r = x[1][i] * g, c = 0.5f * (l + r);
        x[0][i] = l + m * (c - l);
        x[1][i] = r + m * (c - r);
    }
    raise (peakIn, jmax (io.getMagnitude (0, 0, n), io.getMagnitude (1, 0, n)));

    // 2. NAM. The untouched signal is delayed by the same amount, so switching it on and off stays aligned.
    const bool namOn = value (pNamOn) > 0.5f;
    sNamMix.setTargetValue (namOn ? 1.0f : 0.0f);
    sNamIn.setTargetValue (gain (pNamGain));
    sNamOut.setTargetValue (gain (pNamLevel));
    const int lat = jmin (amp.getLatency(), maxLatency);
    for (int i = 0; i < n; ++i)
    {
        bypassDelay.write (x[0][i], x[1][i]);
        for (int c = 0; c < 2; ++c) dryNam.getWritePointer (c)[i] = bypassDelay.read (c, (float) lat);
        bypassDelay.advance();
    }
    bool played = false;
    if (namOn || sNamMix.isSmoothing())
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = sNamIn.getNextValue();
            x[0][i] *= g;
            x[1][i] *= g;
        }
        // One model is enough, at half the CPU, when both sides carry the same signal.
        const bool same = std::memcmp (x[0], x[1], sizeof (float) * (size_t) n) == 0;
        twoModels = twoModels || ! same;
        if (! stereoIn && ! sMono.isSmoothing()) twoModels = false;
        played = amp.process (x, twoModels ? 2 : 1, n);
        if (played && ! twoModels) FloatVectorOperations::copy (x[1], x[0], n);
    }
    else
        sNamIn.skip (n);

    for (int i = 0; i < n; ++i)
    {
        const float m = sNamMix.getNextValue(), g = sNamOut.getNextValue();
        for (int c = 0; c < 2; ++c)
        {
            const float d = dryNam.getReadPointer (c)[i];
            x[c][i] = played ? d + m * (x[c][i] * g - d) : d;
        }
    }

    // 3. Microphones. With no IR in use the signal goes straight through.
    bool anyMic = false;
    for (int s = 0; s < 2; ++s) anyMic = anyMic || (mics[s].isLoaded() && value (micParams[s].on) > 0.5f);
    sDry.setTargetValue (anyMic ? 0.0f : 1.0f);
    for (int i = 0; i < n; ++i)
    {
        const float d = sDry.getNextValue();
        mix.getWritePointer (0)[i] = x[0][i] * d;
        mix.getWritePointer (1)[i] = x[1][i] * d;
    }
    for (int s = 0; s < 2; ++s)
    {
        const auto& m = micParams[s];
        mics[s].process (io, mix, n, { value (m.position), value (m.distance), value (m.level), value (m.pan),
                                       value (m.phase) > 0.5f, value (m.on) > 0.5f });
    }

    // 4. EQ, room, cab level and output
    sHpf.setTargetValue (value (pHpf));   sLpf.setTargetValue (value (pLpf));
    sLow.setTargetValue (value (pLow));   sMid.setTargetValue (value (pMid));   sHigh.setTargetValue (value (pHigh));
    sRoom.setTargetValue (value (pRoom) / 100.0f);
    sCab.setTargetValue (gain (pCab));
    sOut.setTargetValue (gain (pOutput));

    const auto* ml = mix.getReadPointer (0);
    const auto* mr = mix.getReadPointer (1);
    for (int start = 0; start < n; start += 32)
    {
        const int k = jmin (32, n - start);
        const float fh = sHpf.skip (k), fl = sLpf.skip (k);
        // At the ends of their travel both filters are really off.
        hpf.c  = fh <= 20.5f ? Biquad::Coeffs() : Biquad::highPass (fs, fh);
        lpf.c  = fl >= 19900.0f ? Biquad::Coeffs() : Biquad::lowPass (fs, fl);
        low.c  = Biquad::shelf (fs, 120.0, sLow.skip (k), false);
        mid.c  = Biquad::peak (fs, 700.0, 0.7, sMid.skip (k));
        high.c = Biquad::shelf (fs, 3500.0, sHigh.skip (k), true);

        for (int i = start; i < start + k; ++i)
        {
            float v[2] { ml[i], mr[i] };
            for (int c = 0; c < 2; ++c)
                v[c] = high.process (c, mid.process (c, low.process (c, lpf.process (c, hpf.process (c, v[c])))));

            float rl, rr;
            const float amount = sRoom.getNextValue() * 0.7f;
            room.process (v[0], v[1], rl, rr);
            const float g = sCab.getNextValue() * sOut.getNextValue();
            x[0][i] = (v[0] + rl * amount) * g;
            x[1][i] = (v[1] + rr * amount) * g;
        }
    }
    raise (peakOut, jmax (io.getMagnitude (0, 0, n), io.getMagnitude (1, 0, n)));
}

//==============================================================================
String CabFeverProcessor::loadFile (Slot s, const File& f)
{
    if (! f.existsAsFile()) return "File not found: " + f.getFullPathName();
    const auto error = s == nam ? amp.load (f) : mics[s].load (f);
    if (error.isNotEmpty()) return error;
    {
        const ScopedLock sl (infoLock);
        files[s] = f;
    }
    if (s == nam) setLatencySamples (amp.getLatency());
    sendChangeMessage();
    return {};
}

void CabFeverProcessor::clearFile (Slot s)
{
    if (s == nam) { amp.clear(); setLatencySamples (0); }
    else          mics[s].clear();
    {
        const ScopedLock sl (infoLock);
        files[s] = File();
    }
    sendChangeMessage();
}

File CabFeverProcessor::getFile (Slot s) const { const ScopedLock sl (infoLock); return files[s]; }
bool CabFeverProcessor::isLoaded (Slot s) const { return s == nam ? amp.isLoaded() : mics[s].isLoaded(); }

Array<File> CabFeverProcessor::filesBeside (Slot s) const
{
    Array<File> found;
    const auto f = getFile (s);
    if (f != File() && f.getParentDirectory().isDirectory())
    {
        found = f.getParentDirectory().findChildFiles (File::findFiles | File::ignoreHiddenFiles, false, extensionsFor (s));
        std::sort (found.begin(), found.end(), [] (const File& a, const File& b)
                   { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    }
    return found;
}

void CabFeverProcessor::stepFile (Slot s, int direction)
{
    const auto list = filesBeside (s);
    if (list.isEmpty()) return;
    int i = list.indexOf (getFile (s));
    for (int tries = 0; tries < list.size(); ++tries)     // jump over files that do not load
    {
        i = (i + direction + list.size()) % list.size();
        if (loadFile (s, list[i]).isEmpty()) return;
    }
}

//==============================================================================
std::unique_ptr<XmlElement> CabFeverProcessor::describe()
{
    auto xml = params.copyState().createXml();
    for (int s = 0; s < numSlots; ++s) xml->setAttribute (slotNames[s], getFile ((Slot) s).getFullPathName());
    return xml;
}

void CabFeverProcessor::restore (const XmlElement& xml)
{
    auto tree = ValueTree::fromXml (xml);
    for (auto* n : slotNames) tree.removeProperty (n, nullptr);
    params.replaceState (tree);

    for (int i = 0; i < numSlots; ++i)
    {
        const auto s = (Slot) i;
        const auto path = xml.getStringAttribute (slotNames[i]);
        if (File::isAbsolutePath (path) && loadFile (s, File (path)).isEmpty()) continue;

        clearFile (s);
        if (File::isAbsolutePath (path))      // remember what is missing, so the window can say it
        {
            const ScopedLock sl (infoLock);
            files[s] = File (path);
        }
    }
    sendChangeMessage();
}

void CabFeverProcessor::getStateInformation (MemoryBlock& data)
{
    auto xml = describe();
    xml->setAttribute ("preset", currentPreset());
    xml->setAttribute ("zoom", zoomPercent.load());
    copyXmlToBinary (*xml, data);
}

void CabFeverProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return;
    zoomPercent = jlimit (50, 200, xml->getIntAttribute ("zoom", 100));
    {
        const ScopedLock sl (infoLock);
        preset = xml->getStringAttribute ("preset", "Default");
    }
    for (auto* n : { "preset", "zoom" }) xml->removeAttribute (n);
    restore (*xml);
}

File CabFeverProcessor::presetFolder()
{
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile (JucePlugin_Manufacturer).getChildFile (JucePlugin_Name).getChildFile ("Presets");
}

StringArray CabFeverProcessor::presetNames() const
{
    StringArray names;
    for (auto& f : presetFolder().findChildFiles (File::findFiles, false, "*.xml")) names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    names.insert (0, "Default");
    return names;
}

String CabFeverProcessor::currentPreset() const { const ScopedLock sl (infoLock); return preset; }

void CabFeverProcessor::loadPreset (const String& name)
{
    if (name == "Default")
    {
        for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
        for (int s = 0; s < numSlots; ++s) clearFile ((Slot) s);
    }
    else
    {
        auto xml = parseXML (presetFolder().getChildFile (name + ".xml"));
        if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return;
        restore (*xml);
    }
    {
        const ScopedLock sl (infoLock);
        preset = name;
    }
    sendChangeMessage();
}

bool CabFeverProcessor::savePreset (const String& wanted)
{
    const auto name = File::createLegalFileName (wanted.trim());
    if (name.isEmpty() || name.equalsIgnoreCase ("Default")) return false;
    if (! presetFolder().createDirectory().wasOk()) return false;
    if (! describe()->writeTo (presetFolder().getChildFile (name + ".xml"))) return false;
    {
        const ScopedLock sl (infoLock);
        preset = name;
    }
    sendChangeMessage();
    return true;
}

void CabFeverProcessor::stepPreset (int direction)
{
    const auto names = presetNames();
    const int i = jmax (0, names.indexOf (currentPreset()));
    loadPreset (names[(i + direction + names.size()) % names.size()]);
}

AudioProcessorEditor* CabFeverProcessor::createEditor() { return new CabFeverEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter()   { return new CabFeverProcessor(); }
