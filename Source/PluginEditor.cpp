// Cab Fever. Copyright (C) 2027 Marcello Nolasco. SPDX-License-Identifier: AGPL-3.0-only
#include "PluginEditor.h"

using namespace juce;

static const Rectangle<int> namStrip (234, 74, 652, 62);

CabFeverEditor::CabFeverEditor (CabFeverProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      background (ImageFileFormat::loadFrom (BinaryData::background_jpg, BinaryData::background_jpgSize)),
      namSwitch (p.params, ID::namOn, "NAM", true),
      phaseA (p.params, ID::mic (ID::phase, 0), "PHASE"), onA (p.params, ID::mic (ID::on, 0), "ON"),
      phaseB (p.params, ID::mic (ID::phase, 1), "PHASE"), onB (p.params, ID::mic (ID::on, 1), "ON"),
      markerA (p.params, 0, ID::mic (ID::pos, 0), ID::mic (ID::dist, 0)),
      markerB (p.params, 1, ID::mic (ID::pos, 1), ID::mic (ID::dist, 1)),
      stereoChoice (*p.params.getParameter (ID::stereo), [this] (float v)
      {
          mono.setTextColour (v < 0.5f ? Look::accent : juce::Colour (0xffb5ab97));
          stereo.setTextColour (v < 0.5f ? juce::Colour (0xffb5ab97) : Look::accent);
      })
{
    setLookAndFeel (&look);
    addAndMakeVisible (canvas);
    canvas.setBounds (0, 0, W, H);

    auto add = [this] (Component& c, int x, int y, int w, int h) { canvas.addAndMakeVisible (c); c.setBounds (x, y, w, h); };
    auto knob = [this] (const String& id, const String& label, float cx, float cy, float size, bool right = false)
    {
        auto* k = knobs.add (new Knob (proc.params, id, label, size, right));
        canvas.addAndMakeVisible (k);
        k->place (cx, cy);
        return k;
    };

    add (meterIn, 24, 26, 6, 104);
    add (meterOut, 1090, 26, 6, 104);
    knob (ID::input, "INPUT", 84, 58, 66);
    knob (ID::output, "OUTPUT", 1036, 58, 66);

    add (presets, 388, 22, 344, 34);
    add (save, 736, 22, 34, 34);
    presets.onOpen = [this] (Component& c) { presetMenu (c); };
    presets.onStep = [this] (int d) { proc.stepPreset (d); };
    save.onClick = [this] { savePreset(); };

    // NAM strip
    add (namSwitch, 248, 83, 84, 44);
    add (slots[2], 340, 89, 236, 32);
    add (loadNam, 586, 89, 88, 32);
    namKnobs.add (knob (ID::namGain, "GAIN", 707, 105, 42, true));
    namKnobs.add (knob (ID::namLevel, "LEVEL", 808, 105, 42, true));
    loadNam.onClick = [this] { open (Slot::nam); };

    // Microphones
    canvas.addAndMakeVisible (markerA);
    canvas.addAndMakeVisible (markerB);
    for (int s = 0; s < 2; ++s)
    {
        const int x = s == 0 ? 28 : 904;
        const float kx = (float) x + 48.0f;
        add (slots[s], x - 2, 196, 192, 30);
        micKnobs[s].add (knob (ID::mic (ID::pos, s), "POSITION", kx, 284, 64));
        micKnobs[s].add (knob (ID::mic (ID::dist, s), "DISTANCE", kx + 92, 284, 64));
        micKnobs[s].add (knob (ID::mic (ID::level, s), "LEVEL", kx, 408, 64));
        micKnobs[s].add (knob (ID::mic (ID::pan, s), "PAN", kx + 92, 408, 64));
        add (s == 0 ? phaseA : phaseB, x + 16, 503, 64, 42);
        add (s == 0 ? onA : onB, x + 108, 503, 64, 42);
        auto& l = s == 0 ? loadA : loadB;
        add (l, x + 14, 572, 160, 36);
        l.onClick = [this, s] { open ((Slot) s); };
    }
    for (int s = 0; s < 3; ++s)
    {
        slots[s].onOpen = [this, s] (Component& c) { slotMenu ((Slot) s, c); };
        slots[s].onStep = [this, s] (int d) { proc.stepFile ((Slot) s, d); };
    }

    // Bottom row
    const std::pair<const char*, const char*> row[] { { ID::hpf, "HPF" }, { ID::lpf, "LPF" }, { ID::low, "LOW" }, { ID::mid, "MID" },
                                                      { ID::high, "HIGH" }, { ID::room, "ROOM" }, { ID::cabLevel, "CAB LEVEL" } };
    float x = 308;
    for (auto& r : row) { knob (r.first, r.second, x, 700, 50); x += 84; }

    // Footer
    add (mono, 78, 770, mono.idealWidth(), 30);
    add (stereo, 78 + mono.idealWidth() + 21, 770, stereo.idealWidth(), 30);
    add (settings, 1088 - settings.idealWidth(), 770, settings.idealWidth(), 30);
    mono.onClick = [this] { stereoChoice.setValueAsCompleteGesture (0.0f); };
    stereo.onClick = [this] { stereoChoice.setValueAsCompleteGesture (1.0f); };
    settings.onClick = [this] { settingsMenu(); };
    stereoChoice.sendInitialUpdate();

    const int zoom = proc.zoomPercent;      // read first: setting the limits below already resizes the window
    setResizable (true, true);
    setResizeLimits (W / 2, H / 2, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W * zoom / 100, H * zoom / 100);

    proc.addChangeListener (this);
    refresh();
    startTimerHz (30);
}

CabFeverEditor::~CabFeverEditor()
{
    proc.removeChangeListener (this);
    dialog.reset();
    setLookAndFeel (nullptr);
}

void CabFeverEditor::paint (Graphics& g) { g.fillAll (Colour (0xff131211)); }

void CabFeverEditor::resized()
{
    const float scale = (float) getWidth() / (float) W;
    canvas.setTransform (AffineTransform::scale (scale));
    proc.zoomPercent = roundToInt (scale * 100.0f);
}

void CabFeverEditor::paintCanvas (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (background, Rectangle<float> (0, 0, (float) W, (float) H));

    g.setColour (Look::dark.withAlpha (0.6f));
    g.fillRoundedRectangle (namStrip.toFloat(), 8.0f);
    g.setColour (Look::cream.withAlpha (0.22f));
    g.drawRoundedRectangle (namStrip.toFloat().reduced (0.5f), 8.0f, 1.0f);

    for (int s = 0; s < 2; ++s)
    {
        const int x = s == 0 ? 28 : 904;
        g.setColour (Look::dim);
        g.setFont (Look::font (11.0f, Look::semibold, 1.2f));
        g.drawText (s == 0 ? "MIC A" : "MIC B", x, 170, 188, 18, Justification::centred, false);
        g.setColour (Look::cream.withAlpha (0.22f));
        g.fillRect (x + 14, 566, 160, 1);
    }

    g.setColour (Colour (0xffb5ab97));
    g.setFont (Look::font (11.0f, Look::medium, 0.6f));
    g.drawText ("INPUT", 26, 770, 48, 30, Justification::centredLeft, false);
    g.setColour (Look::cream.withAlpha (0.3f));
    g.fillRect (78 + mono.idealWidth() + 10, 779, 1, 12);
}

void CabFeverEditor::Canvas::paintOverChildren (Graphics& g)
{
    if (owner.dropSlot < 0) return;
    const auto zone = owner.dropSlot == Slot::nam ? namStrip.toFloat()
                    : Rectangle<float> (owner.dropSlot == 0 ? 16.0f : 892.0f, 162.0f, 212.0f, 452.0f);
    g.setColour (Look::accent.withAlpha (0.14f));
    g.fillRoundedRectangle (zone, 8.0f);
    g.setColour (Look::accent);
    g.drawRoundedRectangle (zone, 8.0f, 2.0f);
}

//==============================================================================
void CabFeverEditor::timerCallback()
{
    meterIn.push (proc.takePeak (false));
    meterOut.push (proc.takePeak (true));
    updateDimming();
}

void CabFeverEditor::updateDimming()
{
    auto set = [] (Component& c, float a) { if (! approximatelyEqual (c.getAlpha(), a)) c.setAlpha (a); };
    auto isOn = [this] (const String& id) { return proc.params.getRawParameterValue (id)->load() > 0.5f; };
    for (int s = 0; s < 2; ++s)
    {
        const bool on = isOn (ID::mic (ID::on, s));
        for (auto* k : micKnobs[s]) set (*k, on ? 1.0f : 0.4f);
        set (s == 0 ? markerA : markerB, on && proc.isLoaded ((Slot) s) ? 1.0f : 0.5f);
    }
    const float n = isOn (ID::namOn) ? 1.0f : 0.4f;
    for (auto* k : namKnobs) set (*k, n);
    set (slots[2], n);
}

void CabFeverEditor::refresh()
{
    for (int s = 0; s < 3; ++s)
    {
        const auto f = proc.getFile ((Slot) s);
        slots[s].setText (f == File() ? (s == Slot::nam ? "No model loaded" : "No IR loaded")
                          : (proc.isLoaded ((Slot) s) ? "" : "Missing: ") + f.getFileNameWithoutExtension());
    }
    presets.setText (proc.currentPreset());
    updateDimming();
}

//==============================================================================
void CabFeverEditor::load (Slot s, const File& f)
{
    const auto error = proc.loadFile (s, f);
    if (error.isNotEmpty())
        AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                    .withTitle ("Could not load " + f.getFileName()).withMessage (error)
                                    .withButton ("OK", 1).withAssociatedComponent (this), nullptr);
}

void CabFeverEditor::open (Slot s)
{
    static File lastFolder[3];
    auto start = proc.getFile (s).getParentDirectory();
    if (! start.isDirectory() || proc.getFile (s) == File()) start = lastFolder[s];
    if (! start.isDirectory()) start = File::getSpecialLocation (File::userDocumentsDirectory);

    chooser = std::make_unique<FileChooser> (s == Slot::nam ? "Load a NAM model" : "Load an impulse response",
                                             start, CabFeverProcessor::extensionsFor (s));
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this, s] (const FileChooser& c)
                          {
                              const auto f = c.getResult();
                              if (f == File()) return;
                              lastFolder[s] = f.getParentDirectory();
                              load (s, f);
                          });
}

void CabFeverEditor::slotMenu (Slot s, Component& target)
{
    PopupMenu m;
    m.addItem ("Load...", [this, s] { open (s); });
    m.addItem ("Clear", proc.getFile (s) != File(), false, [this, s] { proc.clearFile (s); });
    const auto list = proc.filesBeside (s);
    if (! list.isEmpty())
    {
        m.addSeparator();
        for (auto& f : list)
            m.addItem (f.getFileNameWithoutExtension(), true, f == proc.getFile (s), [this, s, f] { load (s, f); });
    }
    m.setLookAndFeel (&look);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (target).withMinimumWidth (target.getWidth()).withMaximumNumColumns (1));
}

void CabFeverEditor::presetMenu (Component& target)
{
    PopupMenu m;
    for (auto& n : proc.presetNames())
        m.addItem (n, true, n == proc.currentPreset(), [this, n] { proc.loadPreset (n); });
    m.addSeparator();
    m.addItem ("Save as...", [this] { savePreset(); });
    m.setLookAndFeel (&look);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (target).withMinimumWidth (target.getWidth()).withMaximumNumColumns (1));
}

void CabFeverEditor::savePreset()
{
    const auto current = proc.currentPreset();
    dialog = std::make_unique<AlertWindow> ("Save preset", "Name of the preset. An existing one with the same name is replaced.",
                                            MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&look);
    dialog->addTextEditor ("name", current == "Default" ? String() : current);
    dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<CabFeverEditor> (this)] (int result)
    {
        if (safe == nullptr) return;
        const auto name = safe->dialog->getTextEditorContents ("name");
        safe->dialog.reset();
        if (result == 1 && ! safe->proc.savePreset (name))
            AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon).withTitle ("Preset not saved")
                                        .withMessage ("Choose another name. \"Default\" is reserved.").withButton ("OK", 1)
                                        .withAssociatedComponent (safe), nullptr);
    }));
}

void CabFeverEditor::settingsMenu()
{
    PopupMenu size, m;
    for (int z : { 75, 100, 125, 150 })
        size.addItem (String (z) + " %", true, proc.zoomPercent == z, [this, z] { setSize (W * z / 100, H * z / 100); });
    m.addSubMenu ("Window size", size);
    m.addItem ("Show preset folder", [] { CabFeverProcessor::presetFolder().createDirectory(); CabFeverProcessor::presetFolder().revealToUser(); });
    m.addItem ("Source code and licence (AGPLv3)", [] { URL ("https://github.com/marcellonolasco/cab-fever").launchInDefaultBrowser(); });
    m.addSeparator();
    m.addItem (String (JucePlugin_Name) + " " + JucePlugin_VersionString + ", by Marcello Nolasco", false, false, nullptr);
    m.setLookAndFeel (&look);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (settings));
}

//==============================================================================
int CabFeverEditor::dropTarget (const StringArray& paths, int x) const
{
    if (paths.isEmpty()) return -1;
    const File f (paths[0]);
    if (f.hasFileExtension ("nam")) return Slot::nam;
    if (f.hasFileExtension ("wav;aif;aiff;flac")) return x < getWidth() / 2 ? Slot::irA : Slot::irB;
    return -1;
}

bool CabFeverEditor::isInterestedInFileDrag (const StringArray& p) { return dropTarget (p, 0) >= 0; }
void CabFeverEditor::fileDragEnter (const StringArray& p, int x, int) { dropSlot = dropTarget (p, x); canvas.repaint(); }
void CabFeverEditor::fileDragMove (const StringArray& p, int x, int)
{
    const int t = dropTarget (p, x);
    if (t != dropSlot) { dropSlot = t; canvas.repaint(); }
}
void CabFeverEditor::fileDragExit (const StringArray&) { dropSlot = -1; canvas.repaint(); }
void CabFeverEditor::filesDropped (const StringArray& p, int x, int)
{
    const int t = dropTarget (p, x);
    dropSlot = -1;
    canvas.repaint();
    if (t >= 0) load ((Slot) t, File (p[0]));
}
