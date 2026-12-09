#include "PluginEditor.h"

using namespace ccs;
using namespace ccs::ui;

// =====================================================================
MainPanel::MainPanel (StutterProcessor& p)
    : proc (p),
      rate    (p, id::rate,    "Stutter", dRate, true),
      rateHz  (p, id::rateHz,  "Stutter", dRate, true),
      refresh (p, id::refresh, "Refresh", dRefresh, true),
      smooth  (p, id::smooth,  "Smooth", dSmooth),
      chaos   (p, id::chaos,   "Chaos", dChaos),
      shape   (p, id::shape, { "HARD", "SOFT", "SWELL", "DECAY" }),
      freeze  (p, id::freeze,  "FREEZE"),
      reverse (p, id::reverse, "REVERSE"),
      random  (p, id::random,  "RANDOM"),
      modeS (p, id::modeStraight, "STRAIGHT"),
      modeT (p, id::modeTriplet,  "TRIPLET"),
      modeD (p, id::modeDotted,   "DOTTED"),
      pattern (p),
      patOn   (p, id::patOn, "ON"),
      patLen  (p, id::patLen),
      patDest (p, id::patDest),
      patDepth (p, id::patDepth, "Depth", dPatDepth),
      inFader  (p, id::inGain,  "IN"),
      mixFader (p, id::mix,     "MIX", dMix),
      outFader (p, id::outGain, "OUT")
{
    // ---- header --------------------------------------------------------
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn }) addAndMakeVisible (b);
    addAndMakeVisible (presetBox);
    presetBox.setTextWhenNothingSelected ("Init");
    presetBox.onChange = [this]
    {
        const int sel = presetBox.getSelectedId();
        if (sel <= 0) return;
        if (sel < 1000) proc.loadFactoryPreset (sel - 1);
        else if (juce::isPositiveAndBelow (sel - 1000, userPresets.size())) proc.loadUserPreset (userPresets[sel - 1000]);
    };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };
    saveBtn.onClick = [this] { savePreset(); };
    saveBtn.setTooltip ("Guardar tu propio preset");

    // ---- core ------------------------------------------------------------
    for (juce::Component* c : { (juce::Component*) &rate, (juce::Component*) &refresh, (juce::Component*) &smooth,
                                (juce::Component*) &chaos, (juce::Component*) &shape,
                                (juce::Component*) &freeze, (juce::Component*) &reverse, (juce::Component*) &random,
                                (juce::Component*) &inMeter, (juce::Component*) &outMeter,
                                (juce::Component*) &rateHz,
                                (juce::Component*) &modeS, (juce::Component*) &modeT, (juce::Component*) &modeD })
        addAndMakeVisible (c);
    rateHz.setTooltip ("Velocidad libre en Hz (0.01 a 80 Hz), sin amarrarse al tempo");
    modeS.setTooltip ("Agrega las notas normales (1/16, 1/8, 1/4...) a la perilla. Sin ningún botón = Hz libre");
    modeT.setTooltip ("Agrega los tresillos (1/16T, 1/8T...) a la perilla. Sin ningún botón = Hz libre");
    modeD.setTooltip ("Agrega los puntillos (1/16., 1/8. ...) a la perilla. Sin ningún botón = Hz libre");
    modeS.onClick = [this] { modeToggled (modeBitStraight); };
    modeT.onClick = [this] { modeToggled (modeBitTriplet); };
    modeD.onClick = [this] { modeToggled (modeBitDotted); };

    rate.setTooltip ("Velocidad del stutter: de 1/128 (lo más rápido) a 4 compases");
    refresh.setTooltip ("Cada cuánto agarra audio nuevo para repetir");
    smooth.setTooltip ("Suaviza el ataque y el final de cada repetición");
    chaos.setTooltip ("Qué tan loco se pone el modo Random");
    freeze.setTooltip ("Congela el pedazo actual y lo sigue repitiendo");
    reverse.setTooltip ("Las repeticiones suenan al revés");
    random.setTooltip ("Cambia la velocidad, reversa y huecos al azar en cada Refresh (siempre igual en el mismo punto de la canción)");

    // ---- pattern -----------------------------------------------------------
    for (juce::Component* c : { (juce::Component*) &pattern, (juce::Component*) &patOn, (juce::Component*) &patLen,
                                (juce::Component*) &patDest, (juce::Component*) &patDepth, (juce::Component*) &gridBox,
                                (juce::Component*) &drawBtn, (juce::Component*) &shapesBtn })
        addAndMakeVisible (c);

    gridBox.addItemList ({ "Grid 1/4", "Grid 1/8", "Grid 1/16", "Grid 1/32" }, 1);
    gridBox.onChange = [this]
    {
        const int steps[] { 4, 8, 16, 32 };
        const int g = steps[juce::jlimit (0, 3, gridBox.getSelectedItemIndex())];
        proc.uiGrid = g;
        pattern.setGrid (g);
    };
    drawBtn.setClickingTogglesState (true);
    drawBtn.onClick = [this] { pattern.drawMode = drawBtn.getToggleState(); pattern.repaint(); };
    drawBtn.setTooltip ("Modo lápiz: arrastra para pintar escalones (también con Shift)");
    shapesBtn.onClick = [this] { pattern.showShapesMenu(); };
    shapesBtn.setTooltip ("Formas listas para el patrón");
    patOn.setTooltip ("Activa el ritmo dibujado");
    patDest.setTooltip ("Qué controla el dibujo. Volume = recorta el volumen como ShaperBox. Mix (Stutter) = cuándo entra el stutter");
    patLen.setTooltip ("Largo del patrón");
    pattern.setTooltip ("Clic: agrega punto · Arrastra: mueve · Doble clic: borra · Rombo: curva · Clic derecho: formas");

    // ---- fx slots ----------------------------------------------------------
    for (int s = 0; s < 3; ++s)
    {
        slotType[s] = std::make_unique<Choice> (p, id::slotType (s));
        slotA[s]    = std::make_unique<Knob> (p, id::slotA (s), "Knob", dSlot1A + s);
        slotMix[s]  = std::make_unique<Knob> (p, id::slotMix (s), "Mix", dSlot1Mix + s);
        addAndMakeVisible (*slotType[s]);
        addAndMakeVisible (*slotA[s]);
        addAndMakeVisible (*slotMix[s]);
        slotType[s]->onChange = [this] { updateSlotLabels(); };
    }

    // ---- lfos --------------------------------------------------------------
    for (int l = 0; l < 2; ++l)
    {
        lfoRate[l]  = std::make_unique<Choice> (p, id::lfoRate (l));
        lfoShape[l] = std::make_unique<Choice> (p, id::lfoShape (l));
        lfoDest[l]  = std::make_unique<Choice> (p, id::lfoDest (l));
        lfoDepth[l] = std::make_unique<Knob> (p, id::lfoDepth (l), "Depth");
        lfoDest2[l]  = std::make_unique<Choice> (p, id::lfoDest2 (l));
        lfoDepth2[l] = std::make_unique<Knob> (p, id::lfoDepth2 (l), "Depth 2");
        lfoDepth2[l]->setBipolar();
        lfoDest2[l]->setTooltip ("Segundo destino del mismo LFO (con su propio Depth)");
        lfoDepth2[l]->setTooltip ("Cuánto modula el segundo destino (+ o -)");
        addAndMakeVisible (*lfoDest2[l]);
        addAndMakeVisible (*lfoDepth2[l]);
        for (juce::Component* c : { (juce::Component*) lfoRate[l].get(), (juce::Component*) lfoShape[l].get(),
                                    (juce::Component*) lfoDest[l].get(), (juce::Component*) lfoDepth[l].get(),
                                    (juce::Component*) &lfoTrace[l] })
            addAndMakeVisible (c);
        lfoDest[l]->setTooltip ("A dónde manda el LFO: velocidad, refresh, chaos, efectos, volumen, paneo, el otro LFO...");
        lfoDepth[l]->setTooltip ("Cuánto modula (+ o -)");
        lfoDepth[l]->setBipolar();

        lfoFree[l] = std::make_unique<Toggle> (p, id::lfoFree (l), "FREE");
        lfoFree[l]->setTooltip ("FREE: el LFO va en Hz (0.01 - 80 Hz) en vez de amarrado al tempo");
        lfoFree[l]->onClick = [this] { updateFreeVisibility(); };
        addAndMakeVisible (*lfoFree[l]);

        lfoHz[l].setSliderStyle (juce::Slider::LinearBar);
        lfoHz[l].setTextBoxStyle (juce::Slider::TextBoxLeft, false, 0, 0);
        lfoHz[l].setColour (juce::Slider::trackColourId, col::gold.withAlpha (0.35f));
        lfoHz[l].setColour (juce::Slider::textBoxTextColourId, col::text);
        lfoHz[l].setColour (juce::Slider::textBoxOutlineColourId, col::border);
        lfoHz[l].setTooltip ("Velocidad del LFO en Hz: arrastra o doble clic para escribir");
        addAndMakeVisible (lfoHz[l]);
        lfoHzAtt[l] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id::lfoHz (l), lfoHz[l]);
    }

    // ---- footer ------------------------------------------------------------
    addAndMakeVisible (inFader);
    addAndMakeVisible (mixFader);
    addAndMakeVisible (outFader);

    updateSlotLabels();
    updateFreeVisibility();
    setSize (W, H);
    startTimerHz (30);
}

MainPanel::~MainPanel() { stopTimer(); }

// =====================================================================
void MainPanel::resized()
{
    // header
    prevBtn.setBounds (372, 14, 30, 28);
    presetBox.setBounds (406, 14, 270, 28);
    nextBtn.setBounds (680, 14, 30, 28);
    saveBtn.setBounds (716, 14, 64, 28);

    // core
    coreR = { 16, 64, 1008, 228 };
    inMeter.setBounds (28, 84, 10, 188);
    outMeter.setBounds (1002, 84, 10, 188);
    rate.setBounds (48, 70, 190, 176);
    rateHz.setBounds (48, 70, 190, 176);
    modeS.setBounds (40, 252, 74, 24);
    modeT.setBounds (117, 252, 66, 24);
    modeD.setBounds (186, 252, 62, 24);
    refresh.setBounds (802, 70, 190, 176);

    const int rowX = 250 + (540 - 440) / 2;
    smooth.setBounds (rowX, 80, 84, 100);
    shape.setBounds (rowX + 100, 118, 240, 28);
    chaos.setBounds (rowX + 356, 80, 84, 100);

    const int pillX = 250 + (540 - 392) / 2;
    freeze.setBounds (pillX, 210, 120, 34);
    reverse.setBounds (pillX + 136, 210, 120, 34);
    random.setBounds (pillX + 272, 210, 120, 34);

    // pattern
    patR = { 16, 300, 1008, 184 };
    patOn.setBounds (150, 308, 50, 22);
    patDest.setBounds (28, 338, 172, 24);
    patLen.setBounds (28, 368, 84, 24);
    gridBox.setBounds (116, 368, 84, 24);
    patDepth.setBounds (24, 398, 76, 80);
    drawBtn.setBounds (108, 408, 92, 26);
    shapesBtn.setBounds (108, 442, 92, 26);
    pattern.setBounds (212, 310, 802, 164);

    // fx slots + lfos
    const int rowY = 492, rowH = 200;
    for (int s = 0; s < 3; ++s)
    {
        slotR[s] = { 16 + s * 194, rowY, 186, rowH };
        const int x = slotR[s].getX(), y = slotR[s].getY();
        slotType[s]->setBounds (x + 50, y + 8, 128, 24);
        slotA[s]->setBounds (x + 8, y + 52, 84, 124);
        slotMix[s]->setBounds (x + 94, y + 52, 84, 124);
    }
    for (int l = 0; l < 2; ++l)
    {
        lfoR[l] = { 598 + l * 217, rowY, 209, rowH };
        const int x = lfoR[l].getX(), y = lfoR[l].getY();
        lfoDest[l]->setBounds (x + 58, y + 8, 143, 24);
        lfoTrace[l].setBounds (x + 10, y + 38, 189, 28);
        lfoRate[l]->setBounds (x + 10, y + 74, 70, 24);
        lfoHz[l].setBounds (x + 10, y + 74, 70, 24);
        lfoFree[l]->setBounds (x + 83, y + 74, 40, 24);
        lfoShape[l]->setBounds (x + 10, y + 104, 113, 24);
        lfoDepth[l]->setBounds (x + 128, y + 68, 74, 66);
        lfoDest2[l]->setBounds (x + 10, y + 160, 113, 24);
        lfoDepth2[l]->setBounds (x + 128, y + 134, 74, 64);
    }

    // footer
    footR = { 16, 700, 1008, 44 };
    inFader.setBounds (32, 708, 290, 28);
    mixFader.setBounds (375, 708, 290, 28);
    outFader.setBounds (718, 708, 290, 28);
}

void MainPanel::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::bg2, 0, 0, col::bg, 0, (float) H, false));
    g.fillAll();

    // header
    g.setColour (col::gold);
    g.setFont (font (11.0f, true));
    g.drawText ("C A S A   D E   C O P A S", 22, 10, 300, 16, juce::Justification::left);
    g.setColour (col::text);
    g.setFont (font (28.0f, true));
    g.drawText ("STUTTER", 20, 22, 300, 32, juce::Justification::left);

    // cup glyph (simple chalice)
    {
        juce::Path cup;
        const float cx = 186.0f, cy = 34.0f;
        cup.startNewSubPath (cx - 10, cy - 12);
        cup.quadraticTo (cx - 10, cy + 2, cx, cy + 3);
        cup.quadraticTo (cx + 10, cy + 2, cx + 10, cy - 12);
        cup.closeSubPath();
        g.setColour (col::gold);
        g.strokePath (cup, juce::PathStrokeType (2.0f));
        g.drawLine (cx, cy + 3, cx, cy + 11, 2.0f);
        g.drawLine (cx - 6, cy + 12, cx + 6, cy + 12, 2.0f);
    }

    // tempo / sync
    {
        const bool playing = proc.hostPlaying.load();
        g.setFont (font (12.0f, true));
        g.setColour (playing ? col::mod : col::dim);
        g.fillEllipse (842.0f, 23.0f, 8.0f, 8.0f);
        g.setColour (col::text);
        g.drawText (juce::String (proc.hostBpm.load(), 1) + " BPM", 856, 14, 90, 28, juce::Justification::left);
        g.setColour (col::dim);
        g.setFont (font (10.0f, true));
        g.drawText (playing ? "SYNC" : "FREE RUN", 940, 14, 80, 28, juce::Justification::right);
    }

    auto panel = [&] (juce::Rectangle<int> r, const juce::String& title, int titleW = 200)
    {
        g.setColour (col::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (col::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
        if (title.isNotEmpty())
        {
            g.setColour (col::gold);
            g.setFont (font (12.0f, true));
            g.drawText (title, r.getX() + 12, r.getY() + 8, titleW, 24, juce::Justification::left);
        }
    };

    panel (coreR, {});
    g.setColour (col::dim);
    g.setFont (font (11.0f, true));
    g.drawText ("SHAPE", 400, 100, 240, 14, juce::Justification::centred);
    g.drawText ("IN", 22, 70, 22, 12, juce::Justification::centred);
    g.drawText ("OUT", 994, 70, 26, 12, juce::Justification::centred);

    panel (patR, "PATTERN");
    for (int s = 0; s < 3; ++s) panel (slotR[s], "FX " + juce::String (s + 1));
    for (int l = 0; l < 2; ++l)
    {
        panel (lfoR[l], "LFO " + juce::String (l + 1));
        g.setColour (col::dim);
        g.setFont (font (10.0f, true));
        g.drawText ("DESTINO 2", lfoR[l].getX() + 10, lfoR[l].getY() + 144, 113, 14, juce::Justification::left);
    }
    panel (footR, {});

    g.setColour (col::dim.withAlpha (0.7f));
    g.setFont (font (10.0f));
    g.drawText ("free & open source", 800, 278, 200, 12, juce::Justification::centred);
}

// =====================================================================
void MainPanel::timerCallback()
{
    inMeter.push (proc.meterIn.exchange (0.0f));
    outMeter.push (proc.meterOut.exchange (0.0f));

    for (int l = 0; l < 2; ++l)
    {
        lfoTrace[l].active = (lfoDest[l]->getSelectedItemIndex() > 0 && std::abs ((float) lfoDepth[l]->slider.getValue()) > 1.0e-4f)
                          || (lfoDest2[l]->getSelectedItemIndex() > 0 && std::abs ((float) lfoDepth2[l]->slider.getValue()) > 1.0e-4f);
        lfoTrace[l].push (proc.lfoOut[l].load());
    }

    const float ph = proc.patternPhase.load();
    if (std::abs (ph - pattern.playhead) > 1.0e-4f) { pattern.playhead = ph; pattern.repaint(); }

    updateFreeVisibility();
    rate.updateMod(); rateHz.updateMod(); smooth.updateMod(); mixFader.updateMod();
    refresh.updateMod(); chaos.updateMod(); patDepth.updateMod();
    for (int s = 0; s < 3; ++s) { slotA[s]->updateMod(); slotMix[s]->updateMod(); }

    // big rate knob shows the value actually playing (after modulation) from the active wheel
    {
        const int mask = (modeS.getToggleState() ? modeBitStraight : 0) | (modeT.getToggleState() ? modeBitTriplet : 0)
                       | (modeD.getToggleState() ? modeBitDotted : 0);
        const auto& wheel = rateList (mask);
        const int idx = proc.modActive[dRate].load() && proc.activeRateMask.load() == mask
                          ? proc.activeRateIndex.load()
                          : wheel.indexFor (proc.apvts.getRawParameterValue (id::rate)->load());
        rate.setOverrideText (wheel.n > 0 ? wheel.names[juce::jlimit (0, wheel.n - 1, idx)] : juce::String());
        if (proc.modActive[dRate].load())
            rateHz.setOverrideText (hzText (proc.activeRateHz.load()));
        else
            rateHz.setOverrideText ({});
    }

    if (proc.stateVersion.load() != lastStateVersion)
    {
        lastStateVersion = proc.stateVersion.load();
        pattern.reload();
        const int g = proc.uiGrid.load();
        gridBox.setSelectedItemIndex (g <= 4 ? 0 : g <= 8 ? 1 : g <= 16 ? 2 : 3, juce::dontSendNotification);
        pattern.setGrid (g);
        refreshPresetBox();
        updateSlotLabels();
    }
    updateFreeVisibility();

    repaint (830, 10, 200, 36); // tempo readout
}

// A mode button changed: keep the same musical value on the knob if it still exists
// (or the nearest one), and carry it over to Hz when the last button goes off.
void MainPanel::modeToggled (int bit)
{
    const int newMask = (modeS.getToggleState() ? modeBitStraight : 0) | (modeT.getToggleState() ? modeBitTriplet : 0)
                      | (modeD.getToggleState() ? modeBitDotted : 0);
    const int oldMask = newMask ^ bit;
    const double bpm = juce::jmax (20.0, (double) proc.hostBpm.load());
    auto* posP = proc.apvts.getParameter (id::rate);
    auto* hzP  = proc.apvts.getParameter (id::rateHz);

    double beats;
    if (oldMask == 0) beats = (bpm / 60.0) / (double) hzP->convertFrom0to1 (hzP->getValue());
    else
    {
        const auto& w = rateList (oldMask);
        beats = w.beats[w.indexFor (posP->convertFrom0to1 (posP->getValue()))];
    }

    if (newMask == 0)
        hzP->setValueNotifyingHost (hzP->convertTo0to1 (juce::jlimit (minHz, maxHz, (float) ((bpm / 60.0) / beats))));
    else
    {
        const auto& w = rateList (newMask);
        posP->setValueNotifyingHost (posP->convertTo0to1 (w.posFor (w.nearest (beats))));
    }
    updateFreeVisibility();
}

void MainPanel::updateFreeVisibility()
{
    const bool rf = ! (modeS.getToggleState() || modeT.getToggleState() || modeD.getToggleState());
    rate.setVisible (! rf); rateHz.setVisible (rf);
    for (int l = 0; l < 2; ++l)
    {
        const bool lf = proc.apvts.getRawParameterValue (id::lfoFree (l))->load() > 0.5f;
        lfoRate[l]->setVisible (! lf); lfoHz[l].setVisible (lf);
    }
}

void MainPanel::updateSlotLabels()
{
    for (int s = 0; s < 3; ++s)
    {
        const int t = juce::jmax (0, slotType[s]->getSelectedItemIndex());
        slotA[s]->setName (fxKnobNames[t]);
        slotA[s]->setEnabled (t != 0);
        slotMix[s]->setEnabled (t != 0);
        slotA[s]->setAlpha (t != 0 ? 1.0f : 0.4f);
        slotMix[s]->setAlpha (t != 0 ? 1.0f : 0.4f);
    }
}

void MainPanel::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("Factory");
    const auto& f = proc.getFactoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        presetBox.addItem (f[(size_t) i].name, i + 1);

    userPresets = StutterProcessor::getUserPresetFolder().findChildFiles (juce::File::findFiles, false, "*.ccstutter");
    userPresets.sort();
    if (! userPresets.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("User");
        for (int i = 0; i < userPresets.size(); ++i)
            presetBox.addItem (userPresets[i].getFileNameWithoutExtension(), 1000 + i);
    }

    if (proc.currentFactory >= 0)
        presetBox.setSelectedId (proc.currentFactory + 1, juce::dontSendNotification);
    else
    {
        for (int i = 0; i < userPresets.size(); ++i)
            if (userPresets[i].getFileNameWithoutExtension() == proc.currentPresetName)
            { presetBox.setSelectedId (1000 + i, juce::dontSendNotification); return; }
        presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    }
}

void MainPanel::stepPreset (int delta)
{
    juce::Array<int> ids;
    for (int i = 0; i < presetBox.getNumItems(); ++i) ids.add (presetBox.getItemId (i));
    if (ids.isEmpty()) return;
    int pos = ids.indexOf (presetBox.getSelectedId());
    pos = pos < 0 ? 0 : (pos + delta + ids.size()) % ids.size();
    presetBox.setSelectedId (ids[pos], juce::sendNotificationSync);
}

void MainPanel::savePreset()
{
    auto folder = StutterProcessor::getUserPresetFolder();
    auto suggested = proc.currentPresetName.isEmpty() ? juce::String ("My Preset") : proc.currentPresetName;
    chooser = std::make_unique<juce::FileChooser> ("Save preset", folder.getChildFile (suggested + ".ccstutter"), "*.ccstutter");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (proc.saveUserPreset (f.withFileExtension (".ccstutter")))
                                  ++proc.stateVersion;
                          });
}

// =====================================================================
StutterEditor::StutterEditor (StutterProcessor& p)
    : AudioProcessorEditor (&p), main (p)
{
    main.setLookAndFeel (&lnf);
    addAndMakeVisible (main);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) MainPanel::W / (double) MainPanel::H);
    setResizeLimits ((int) (MainPanel::W * 0.7), (int) (MainPanel::H * 0.7),
                     (int) (MainPanel::W * 1.6), (int) (MainPanel::H * 1.6));
    setSize (MainPanel::W, MainPanel::H);
}

StutterEditor::~StutterEditor() { main.setLookAndFeel (nullptr); }

void StutterEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainPanel::W;
    main.setBounds (0, 0, MainPanel::W, MainPanel::H);
    main.setTransform (juce::AffineTransform::scale (scale));
}
