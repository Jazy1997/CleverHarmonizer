#include "PluginEditor.h"
#include <algorithm>

using C = SerumLAF;

// ─────────────────────────── small helpers ───────────────────────────────────

static void labelStyle(juce::Label& l, const juce::String& txt,
                        float size = 10.5f, bool dim = true)
{
    l.setText(txt, juce::dontSendNotification);
    l.setColour(juce::Label::textColourId,
                juce::Colour(dim ? C::C_TEXT_DIM : C::C_TEXT));
    l.setFont(juce::Font(juce::FontOptions().withHeight(size)));
    l.setJustificationType(juce::Justification::centredLeft);
}

static void setupSliderH(juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 16);
    labelStyle(l, name);
}

static void setupSliderV(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::LinearVertical);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 40, 14);
}

static void setupKnob(juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 40, 14);
    l.setText(name, juce::dontSendNotification);
    l.setColour(juce::Label::textColourId, juce::Colour(C::C_TEXT_DIM));
    l.setFont(juce::Font(juce::FontOptions().withHeight(10.0f)));
    l.setJustificationType(juce::Justification::centred);
}

static void setupPan(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
}

// ─────────────────────────── constructor ─────────────────────────────────────

CleverVoicingEditor::CleverVoicingEditor(CleverVoicingProcessor& p)
    : AudioProcessorEditor(&p), processor(p), voicingTable(p.getVoicingMatrix())
{
    setLookAndFeel(&laf);
    setSize(1020, 600);
    buildUI();

    voicingTable.onMatrixChanged = [this] { processor.voicingMatrixChanged(); };

    startTimerHz(20);
}

CleverVoicingEditor::~CleverVoicingEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

// ─────────────────────────── buildUI ─────────────────────────────────────────

void CleverVoicingEditor::buildUI()
{
    auto& apvts = processor.apvts();

    // ── VU meter ──────────────────────────────────────────────────────────
    addAndMakeVisible(inputVU);
    addAndMakeVisible(outputVU);

    // ── Stability ─────────────────────────────────────────────────────────
    setupKnob(stabilitySlider, stabilityLabel, "STABILITY");
    stabilitySlider.setRange(0, 4, 1);
    addAndMakeVisible(stabilitySlider);
    addAndMakeVisible(stabilityLabel);
    stabilityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "stability", stabilitySlider);

    // ── Harmony Mix ───────────────────────────────────────────────────────
    setupSliderH(harmonyMixSlider, harmonyMixLabel, "HARMONY MIX");
    addAndMakeVisible(harmonyMixSlider);
    addAndMakeVisible(harmonyMixLabel);
    harmonyMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "harmonyMix", harmonyMixSlider);

    // ── Glide ─────────────────────────────────────────────────────────────
    setupSliderH(glideSlider, glideLabel, "GLIDE (ms)");
    addAndMakeVisible(glideSlider);
    addAndMakeVisible(glideLabel);
    glideAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "glideTime", glideSlider);

    glideModeButton.setClickingTogglesState(true);
    glideModeButton.setButtonText("SMOOTH");
    addAndMakeVisible(glideModeButton);
    glideModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "glideMode", glideModeButton);

    // ── Root buttons ──────────────────────────────────────────────────────
    labelStyle(rootSectionLabel, "ROOT", 9.5f, true);
    addAndMakeVisible(rootSectionLabel);

    static const char* nn[] = {"C","C#","D","D#","E","F","F#","G","Ab","A","Bb","B"};
    for (int i = 0; i < 12; ++i)
    {
        rootButtons[i].setButtonText(nn[i]);
        rootButtons[i].setClickingTogglesState(false);
        addAndMakeVisible(rootButtons[i]);
        const int ni = i;
        rootButtons[i].onClick = [this, ni]
        {
            processor.apvts().getParameter("root")->setValueNotifyingHost(
                processor.apvts().getParameter("root")->convertTo0to1(
                    static_cast<float>(ni)));
        };
    }

    // ── Chord type ────────────────────────────────────────────────────────
    labelStyle(chordTypeSectionLabel, "CHORD TYPE", 9.5f, true);
    addAndMakeVisible(chordTypeSectionLabel);
    addAndMakeVisible(voicingTypeCombo);
    rebuildVoicingCombo();

    voicingTypeCombo.onChange = [this]
    {
        int idx = voicingTypeCombo.getSelectedItemIndex();
        if (idx < 0) idx = 0;
        processor.apvts().getParameter("voicingType")->setValueNotifyingHost(
            processor.apvts().getParameter("voicingType")->convertTo0to1(
                static_cast<float>(idx)));
        voicingTable.setDisplayedType(idx);
    };

    addTypeButton.setButtonText("+");
    addTypeButton.onClick = [this] { onAddVoicingType(); };
    addAndMakeVisible(addTypeButton);

    // ── Center: table + buttons ───────────────────────────────────────────
    addAndMakeVisible(voicingTable);

    importButton  .setButtonText("IMPORT CSV");   importButton  .onClick = [this] { onImportCSV(); };
    exportButton  .setButtonText("EXPORT CSV");   exportButton  .onClick = [this] { onExportCSV(); };
    copyTypeButton.setButtonText("COPY TYPE");    copyTypeButton.onClick = [this] { onCopyVoicingType(); };
    randomizeButton.setButtonText("RANDOMIZE");  randomizeButton.onClick = [this] { onRandomizeVoicingType(); };
    addAndMakeVisible(importButton);
    addAndMakeVisible(exportButton);
    addAndMakeVisible(copyTypeButton);
    addAndMakeVisible(randomizeButton);

    // ── Per-voice faders ──────────────────────────────────────────────────
    static const char* vn[] = {"V1","V2","V3","V4"};
    for (int v = 0; v < 4; ++v)
    {
        voiceLabel[v].setText(vn[v], juce::dontSendNotification);
        voiceLabel[v].setColour(juce::Label::textColourId, juce::Colour(C::C_ACCENT));
        voiceLabel[v].setFont(juce::Font(juce::FontOptions().withHeight(11.0f).withStyle("Bold")));
        voiceLabel[v].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(voiceLabel[v]);

        setupSliderV(voiceVolSlider[v]);
        addAndMakeVisible(voiceVolSlider[v]);

        setupPan(voicePanSlider[v]);
        addAndMakeVisible(voicePanSlider[v]);

        labelStyle(voicePanLabel[v], "PAN", 9.0f, true);
        voicePanLabel[v].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(voicePanLabel[v]);

        voiceVolAttachment[v] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, "voice" + juce::String(v) + "Vol", voiceVolSlider[v]);
        voicePanAttachment[v] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, "voice" + juce::String(v) + "Pan", voicePanSlider[v]);
    }

    // ── Right: pitch info ─────────────────────────────────────────────────
    pitchInfoLabel.setText("INPUT: ---\nINTERVAL: ---", juce::dontSendNotification);
    pitchInfoLabel.setColour(juce::Label::textColourId,       juce::Colour(C::C_TEXT_DIM));
    pitchInfoLabel.setColour(juce::Label::backgroundColourId, juce::Colour(C::C_PANEL));
    pitchInfoLabel.setFont(juce::Font(juce::FontOptions().withHeight(11.0f)));
    pitchInfoLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(pitchInfoLabel);

    // ── Right: gain ───────────────────────────────────────────────────────
    setupSliderH(gainSlider, gainLabel, "OUTPUT GAIN");
    addAndMakeVisible(gainSlider);
    addAndMakeVisible(gainLabel);
    gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "gain", gainSlider);

    updateRootButtons();
}

// ─────────────────────────── layout ──────────────────────────────────────────

void CleverVoicingEditor::resized()
{
    auto b = getLocalBounds().reduced(10);
    layoutLeft  (b.removeFromLeft(215));
    b.removeFromLeft(8);
    layoutRight(b.removeFromRight(215));
    b.removeFromRight(8);
    layoutCenter(b);
}

void CleverVoicingEditor::layoutLeft(juce::Rectangle<int> a)
{
    a.removeFromTop(28); // panel header

    // VU + Stability
    auto topRow = a.removeFromTop(96);
    inputVU.setBounds(topRow.removeFromLeft(28).reduced(0, 4));
    topRow.removeFromLeft(8);
    auto stabCol = topRow;
    stabilitySlider.setBounds(stabCol.removeFromTop(70));
    stabilityLabel .setBounds(stabCol.removeFromTop(15));
    a.removeFromTop(10);

    // Harmony Mix
    harmonyMixLabel .setBounds(a.removeFromTop(13));
    harmonyMixSlider.setBounds(a.removeFromTop(22));
    a.removeFromTop(8);

    // Glide
    glideLabel.setBounds(a.removeFromTop(13));
    auto gr = a.removeFromTop(22);
    glideSlider.setBounds(gr.removeFromLeft(142));
    gr.removeFromLeft(4);
    glideModeButton.setBounds(gr);
    a.removeFromTop(10);

    // Root
    rootSectionLabel.setBounds(a.removeFromTop(13));
    a.removeFromTop(3);
    auto ra = a.removeFromTop(62);
    auto r1 = ra.removeFromTop(29);
    for (int i = 0; i < 6; ++i) rootButtons[i].setBounds(r1.removeFromLeft(35).reduced(1));
    for (int i = 6; i < 12; ++i) rootButtons[i].setBounds(ra.removeFromLeft(35).reduced(1));
    a.removeFromTop(10);

    // Chord type
    chordTypeSectionLabel.setBounds(a.removeFromTop(13));
    a.removeFromTop(3);
    auto cr = a.removeFromTop(24);
    voicingTypeCombo.setBounds(cr.removeFromLeft(152).reduced(0, 1));
    cr.removeFromLeft(4);
    addTypeButton.setBounds(cr.reduced(0, 1));
}

void CleverVoicingEditor::layoutCenter(juce::Rectangle<int> a)
{
    a.removeFromTop(28); // panel header

    // Action buttons
    auto br = a.removeFromTop(24);
    importButton   .setBounds(br.removeFromLeft(90).reduced(1));
    exportButton   .setBounds(br.removeFromLeft(90).reduced(1));
    copyTypeButton .setBounds(br.removeFromLeft(80).reduced(1));
    randomizeButton.setBounds(br.removeFromLeft(80).reduced(1));
    a.removeFromTop(4);

    // Voice strip at bottom
    auto vs = a.removeFromBottom(110);
    a.removeFromBottom(4);

    // Table
    voicingTable.setBounds(a);

    // Voice columns
    const int cw = vs.getWidth() / 4;
    for (int v = 0; v < 4; ++v)
    {
        auto col = vs.removeFromLeft(cw).reduced(6, 2);
        voiceLabel[v].setBounds(col.removeFromTop(16));
        col.removeFromTop(2);
        voicePanLabel[v] .setBounds(col.removeFromBottom(12));
        voicePanSlider[v].setBounds(col.removeFromBottom(18));
        col.removeFromBottom(2);
        voiceVolSlider[v].setBounds(col);
    }
}

void CleverVoicingEditor::layoutRight(juce::Rectangle<int> a)
{
    a.removeFromTop(28); // panel header

    // Piano keyboard
    pianoArea = a.removeFromTop(68).reduced(0, 4);
    a.removeFromTop(4);

    // Pitch info
    pitchInfoLabel.setBounds(a.removeFromTop(40));
    a.removeFromTop(6);

    // Voicing chart (most of remaining space)
    auto outputStrip = a.removeFromBottom(68);
    chartArea = a.reduced(0, 4);

    // Output strip
    auto vuC = outputStrip.removeFromLeft(28);
    outputVU.setBounds(vuC.reduced(0, 4));
    outputStrip.removeFromLeft(6);
    gainLabel .setBounds(outputStrip.removeFromTop(13));
    gainSlider.setBounds(outputStrip.removeFromTop(22));
}

// ─────────────────────────── paint ───────────────────────────────────────────

void CleverVoicingEditor::paint(juce::Graphics& g)
{
    // Body
    g.fillAll(juce::Colour(C::C_BG));

    // Title bar
    g.setColour(juce::Colour(C::C_PANEL));
    g.fillRect(0, 0, getWidth(), 28);
    g.setColour(juce::Colour(C::C_ACCENT));
    g.setFont(juce::Font(juce::FontOptions().withHeight(14.0f).withStyle("Bold")));
    g.drawText("CLEVER VOICING", juce::Rectangle<int>(0, 0, getWidth(), 28),
               juce::Justification::centred);
    g.setColour(juce::Colour(C::C_BORDER));
    g.drawHorizontalLine(28, 0.0f, static_cast<float>(getWidth()));

    // Three panels
    auto b = getLocalBounds().reduced(10);
    b.removeFromTop(28);

    auto leftR   = b.removeFromLeft(215);
    b.removeFromLeft(8);
    auto rightR  = b.removeFromRight(215);
    b.removeFromRight(8);

    drawPanel(g, leftR,  "INPUT & CONTEXT");
    drawPanel(g, rightR, "VISUALIZATION & OUTPUT");
    drawPanel(g, b,      "VOICING MIXER");

    // Voice strip separator
    g.setColour(juce::Colour(C::C_BORDER).withAlpha(0.5f));
    int stripY = getHeight() - 10 - 110 - 4;
    g.drawHorizontalLine(stripY,
                         static_cast<float>(leftR.getRight() + 8),
                         static_cast<float>(rightR.getX() - 8));

    // Piano and chart
    drawPianoOctave(g, pianoArea,
                    lastDetectedMidi > 0.0f
                        ? (static_cast<int>(lastDetectedMidi) % 12) : -1);
    drawVoicingChart(g, chartArea);
}

void CleverVoicingEditor::drawPanel(juce::Graphics& g,
                                     juce::Rectangle<int> r,
                                     const juce::String& title)
{
    // Panel background
    g.setColour(juce::Colour(C::C_PANEL));
    g.fillRoundedRectangle(r.toFloat(), 4.0f);

    // Border with subtle accent glow
    g.setColour(juce::Colour(C::C_BORDER));
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, 1.0f);

    // Header stripe
    auto hdr = r.removeFromTop(24);
    g.setColour(juce::Colour(C::C_PANEL2));
    g.fillRect(hdr);
    g.setColour(juce::Colour(C::C_ACCENT));
    g.drawHorizontalLine(hdr.getBottom(),
                         static_cast<float>(r.getX()),
                         static_cast<float>(r.getRight()));
    g.setColour(juce::Colour(C::C_TEXT_DIM));
    g.setFont(juce::Font(juce::FontOptions().withHeight(10.5f)));
    g.drawText(title, hdr, juce::Justification::centred);
}

void CleverVoicingEditor::drawPianoOctave(juce::Graphics& g,
                                           juce::Rectangle<int> r,
                                           int pitchClass)
{
    if (r.isEmpty()) return;

    static const int wPC[]    = {0,2,4,5,7,9,11};
    static const int bAfter[] = {0,1,3,4,5};
    static const int bPC[]    = {1,3,6,8,10};

    const int ww = r.getWidth() / 7;
    const int wh = r.getHeight();
    const int bw = ww * 6 / 10;
    const int bh = wh * 62 / 100;
    const int x0 = r.getX(), y0 = r.getY();

    // White keys
    for (int i = 0; i < 7; ++i)
    {
        bool hi = (wPC[i] == pitchClass);
        g.setColour(hi ? juce::Colour(C::C_ACCENT) : juce::Colour(0xffe8e8f0));
        g.fillRoundedRectangle(static_cast<float>(x0 + i * ww + 1),
                               static_cast<float>(y0), static_cast<float>(ww - 2),
                               static_cast<float>(wh), 2.0f);
        g.setColour(juce::Colour(C::C_BORDER));
        g.drawRect(x0 + i * ww, y0, ww, wh);
    }
    // Black keys
    for (int i = 0; i < 5; ++i)
    {
        int  bx = x0 + (bAfter[i] + 1) * ww - bw / 2;
        bool hi = (bPC[i] == pitchClass);
        g.setColour(hi ? juce::Colour(C::C_ACCENT) : juce::Colour(0xff111122));
        g.fillRoundedRectangle(static_cast<float>(bx), static_cast<float>(y0),
                               static_cast<float>(bw), static_cast<float>(bh), 2.0f);
        g.setColour(juce::Colour(C::C_BORDER));
        g.drawRect(bx, y0, bw, bh);
    }
}

void CleverVoicingEditor::drawVoicingChart(juce::Graphics& g, juce::Rectangle<int> r)
{
    if (r.isEmpty()) return;

    g.setColour(juce::Colour(C::C_PANEL2));
    g.fillRoundedRectangle(r.toFloat(), 3.0f);
    g.setColour(juce::Colour(C::C_BORDER));
    g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);

    auto inner = r.reduced(8, 6);

    g.setColour(juce::Colour(C::C_TEXT_DIM));
    g.setFont(juce::Font(juce::FontOptions().withHeight(9.5f)));
    g.drawText("VOICING CHART", inner.removeFromTop(13), juce::Justification::centred);

    if (lastDetectedMidi <= 0.0f)
    {
        g.setColour(juce::Colour(C::C_TEXT_DIM));
        g.drawText("sing to see chart", inner, juce::Justification::centred);
        return;
    }

    const float semMin = -14.0f, semMax = 0.0f;
    const int   h  = inner.getHeight();
    const int   x0 = inner.getX() + 24;
    const int   x1 = inner.getRight() - 6;

    // Grid lines + labels
    static const int ticks[] = {0, -3, -7, -12};
    for (int t : ticks)
    {
        float y = juce::jmap(static_cast<float>(t), semMin, semMax,
                             static_cast<float>(inner.getBottom()),
                             static_cast<float>(inner.getY()));
        g.setColour(juce::Colour(C::C_BORDER));
        g.drawHorizontalLine(static_cast<int>(y),
                             static_cast<float>(x0), static_cast<float>(x1));
        g.setColour(juce::Colour(C::C_TEXT_DIM));
        g.setFont(juce::Font(juce::FontOptions().withHeight(8.0f)));
        g.drawText(juce::String(t),
                   inner.getX(), static_cast<int>(y) - 5, 20, 10,
                   juce::Justification::centredRight);
    }

    // Voice dots
    static const juce::Colour vc[] = {
        juce::Colour(0xffff6a00),  // V1 orange
        juce::Colour(0xff00ccff),  // V2 cyan
        juce::Colour(0xff88ff44),  // V3 green
        juce::Colour(0xffcc44ff)   // V4 purple
    };

    for (int v = 0; v < 4; ++v)
    {
        float offset = processor.getCurrentOffset(v);
        float y = juce::jmap(offset, semMin, semMax,
                             static_cast<float>(inner.getBottom()),
                             static_cast<float>(inner.getY()));
        y = juce::jlimit(static_cast<float>(inner.getY()),
                         static_cast<float>(inner.getBottom()), y);
        float xd = x0 + 6.0f + v * ((x1 - x0 - 12) / 3.0f);

        // Glow
        g.setColour(vc[v].withAlpha(0.2f));
        g.fillEllipse(xd - 8, y - 8, 16, 16);
        // Dot
        g.setColour(vc[v]);
        g.fillEllipse(xd - 5, y - 5, 10, 10);
        g.setColour(juce::Colour(C::C_BG));
        g.drawEllipse(xd - 5, y - 5, 10, 10, 1.0f);
        // Label
        g.setColour(vc[v]);
        g.setFont(juce::Font(juce::FontOptions().withHeight(8.0f)));
        g.drawText("V" + juce::String(v + 1),
                   static_cast<int>(xd) - 8, static_cast<int>(y) + 6,
                   16, 9, juce::Justification::centred);
    }
}

// ─────────────────────────── timer ───────────────────────────────────────────

void CleverVoicingEditor::timerCallback()
{
    auto& apvts = processor.apvts();
    int curRoot  = static_cast<int>(apvts.getRawParameterValue("root")->load());
    int curType  = static_cast<int>(apvts.getRawParameterValue("voicingType")->load());
    int numTypes = processor.getVoicingMatrix().getNumTypes();
    float midi   = processor.getLastDetectedMidi();

    inputVU.updatePeak(processor.getInputPeak());
    inputVU.tick();
    outputVU.tick();

    if (curRoot != lastRoot)         { lastRoot = curRoot; updateRootButtons(); }
    if (numTypes != lastNumTypes)    { lastNumTypes = numTypes; rebuildVoicingCombo(); }
    if (curType != lastVoicingType)
    {
        lastVoicingType = curType;
        voicingTypeCombo.setSelectedItemIndex(curType, juce::dontSendNotification);
        voicingTable.setDisplayedType(curType);
    }

    if (midi != lastDetectedMidi)
    {
        lastDetectedMidi = midi;
        repaint();

        if (midi > 0.0f)
        {
            static const char* nms[] = {"C","C#","D","D#","E","F","F#","G","Ab","A","Bb","B"};
            int mi  = static_cast<int>(midi);
            int oct = mi / 12 - 1;
            int pc  = mi % 12;
            int idx = (pc - curRoot + 12) % 12;
            static const char* inames[] = {"R","b9","2/9","#9/b3","3","4",
                                            "#4/b5","5","#5/b13","6","b7","maj7"};
            pitchInfoLabel.setText(
                juce::String(nms[pc]) + juce::String(oct) +
                "  (midi " + juce::String(mi) + ")\n" +
                "interval: " + inames[idx],
                juce::dontSendNotification);
            pitchInfoLabel.setColour(juce::Label::textColourId,
                                     juce::Colour(C::C_TEXT));
        }
        else
        {
            pitchInfoLabel.setText("---\n---", juce::dontSendNotification);
            pitchInfoLabel.setColour(juce::Label::textColourId,
                                     juce::Colour(C::C_TEXT_DIM));
        }
    }
}

void CleverVoicingEditor::updateRootButtons()
{
    int cur = static_cast<int>(processor.apvts().getRawParameterValue("root")->load());
    for (int i = 0; i < 12; ++i)
        rootButtons[i].setToggleState(i == cur, juce::dontSendNotification);
}

void CleverVoicingEditor::rebuildVoicingCombo()
{
    int sel = voicingTypeCombo.getSelectedItemIndex();
    voicingTypeCombo.clear(juce::dontSendNotification);
    auto& vm = processor.getVoicingMatrix();
    for (int t = 0; t < vm.getNumTypes(); ++t)
        voicingTypeCombo.addItem(juce::String(vm.getTypeName(t)), t + 1);
    int ns = juce::jlimit(0, juce::jmax(0, vm.getNumTypes() - 1), sel);
    voicingTypeCombo.setSelectedItemIndex(ns, juce::dontSendNotification);
    voicingTable.setDisplayedType(ns);
}

// ─────────────────────────── chord type actions ───────────────────────────────

void CleverVoicingEditor::onAddVoicingType()
{
    auto* dlg = new juce::AlertWindow("New Chord Type", "Name:", juce::AlertWindow::NoIcon);
    dlg->addTextEditor("name", "");
    dlg->addButton("Add", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dlg->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dlg->enterModalState(true,
        juce::ModalCallbackFunction::create([this, dlg](int r) {
            if (r == 1) {
                juce::String name = dlg->getTextEditorContents("name").trim();
                if (name.isNotEmpty()) {
                    auto& vm = processor.getVoicingMatrix();
                    if (vm.getNumTypes() < VoicingMatrix::MAX_TYPES) {
                        vm.addType(name.toStdString());
                        processor.voicingMatrixChanged();
                        int idx = vm.getNumTypes() - 1;
                        rebuildVoicingCombo();
                        voicingTypeCombo.setSelectedItemIndex(idx, juce::sendNotification);
                        processor.apvts().getParameter("voicingType")->setValueNotifyingHost(
                            processor.apvts().getParameter("voicingType")->convertTo0to1(
                                static_cast<float>(idx)));
                    }
                }
            }
        }), true);
}

void CleverVoicingEditor::onCopyVoicingType()
{
    auto& vm  = processor.getVoicingMatrix();
    int   src = voicingTypeCombo.getSelectedItemIndex();
    if (src < 0 || vm.getNumTypes() >= VoicingMatrix::MAX_TYPES) return;
    vm.addType(vm.getTypeName(src) + " (copy)");
    int dst = vm.getNumTypes() - 1;
    for (int i = 0; i < VoicingMatrix::NUM_INTERVALS; ++i)
        for (int v = 0; v < VoicingMatrix::NUM_VOICES; ++v)
            vm.setOffset(dst, i, v, vm.getOffset(src, i, v));
    processor.voicingMatrixChanged();
    rebuildVoicingCombo();
    voicingTypeCombo.setSelectedItemIndex(dst, juce::sendNotification);
}

void CleverVoicingEditor::onRandomizeVoicingType()
{
    auto& vm  = processor.getVoicingMatrix();
    int   idx = voicingTypeCombo.getSelectedItemIndex();
    if (idx < 0) return;
    juce::Random rng;
    for (int i = 0; i < VoicingMatrix::NUM_INTERVALS; ++i)
    {
        int vals[4];
        for (int v = 0; v < 4; ++v) vals[v] = -(rng.nextInt(13) + 1);
        std::sort(vals, vals + 4, std::greater<int>());
        for (int v = 0; v < 4; ++v) vm.setOffset(idx, i, v, vals[v]);
    }
    processor.voicingMatrixChanged();
    voicingTable.refresh();
}

// ─────────────────────────── CSV ─────────────────────────────────────────────

void CleverVoicingEditor::onImportCSV()
{
    auto ch = std::make_shared<juce::FileChooser>("Import Voicing CSV",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory), "*.csv");
    ch->launchAsync(juce::FileBrowserComponent::openMode |
                    juce::FileBrowserComponent::canSelectFiles,
        [this, ch](const juce::FileChooser& fc) {
            auto f = fc.getResult();
            if (!f.existsAsFile()) return;
            if (!processor.importVoicingCSV(f.loadFileAsString())) {
                juce::AlertWindow::showMessageBoxAsync(
                    juce::AlertWindow::WarningIcon, "Import Error",
                    "Could not parse the CSV file.");
                return;
            }
            rebuildVoicingCombo(); voicingTable.refresh();
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::InfoIcon, "Import", "Voicing matrix imported.");
        });
}

void CleverVoicingEditor::onExportCSV()
{
    auto ch = std::make_shared<juce::FileChooser>("Export Voicing CSV",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
            .getChildFile("CleverVoicing_export.csv"), "*.csv");
    ch->launchAsync(juce::FileBrowserComponent::saveMode |
                    juce::FileBrowserComponent::canSelectFiles,
        [this, ch](const juce::FileChooser& fc) {
            auto f = fc.getResult();
            if (f == juce::File{}) return;
            f.withFileExtension(".csv").replaceWithText(processor.exportVoicingCSV());
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::InfoIcon, "Export",
                "Saved to:\n" + f.getFullPathName());
        });
}
