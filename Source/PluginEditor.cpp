#include "PluginEditor.h"
#include <algorithm>

using C = SerumLAF;

// ─────────────────────────── helpers ─────────────────────────────────────────

static void makeSliderNoBox(juce::Slider& s, bool vertical = false)
{
    s.setSliderStyle(vertical ? juce::Slider::LinearVertical
                              : juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
}

static void makeKnob(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
}

static void makePan(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
}

static void sectionLabel(juce::Label& l, const juce::String& txt)
{
    l.setText(txt, juce::dontSendNotification);
    l.setColour(juce::Label::textColourId, juce::Colour(C::C_TEXT_DIM));
    l.setFont(juce::Font(juce::FontOptions().withHeight(9.5f)));
    l.setJustificationType(juce::Justification::centredLeft);
}

static void valueLabel(juce::Label& l)
{
    l.setColour(juce::Label::textColourId, juce::Colour(C::C_TEXT));
    l.setFont(juce::Font(juce::FontOptions().withHeight(10.5f)));
    l.setJustificationType(juce::Justification::centredRight);
}

// ─────────────────────────── constructor ─────────────────────────────────────

CleverVoicingEditor::CleverVoicingEditor(CleverVoicingProcessor& p)
    : AudioProcessorEditor(&p), processor(p), voicingTable(p.getVoicingMatrix())
{
    setLookAndFeel(&laf);
    setSize(1040, 640);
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

    // ── Input VU ─────────────────────────────────────────────────────────
    addAndMakeVisible(inputVU);

    // ── Stability (knob) ──────────────────────────────────────────────────
    makeKnob(stabilitySlider);
    stabilitySlider.setRange(0, 4, 1);
    addAndMakeVisible(stabilitySlider);
    sectionLabel(stabilityLabel, "STABILITY");
    addAndMakeVisible(stabilityLabel);
    valueLabel(stabilityValue);
    addAndMakeVisible(stabilityValue);
    stabilityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "stability", stabilitySlider);

    // ── Harmony Mix ───────────────────────────────────────────────────────
    makeSliderNoBox(harmonyMixSlider);
    addAndMakeVisible(harmonyMixSlider);
    sectionLabel(harmonyMixLabel, "HARMONY MIX");
    addAndMakeVisible(harmonyMixLabel);
    valueLabel(harmonyMixValue);
    addAndMakeVisible(harmonyMixValue);
    harmonyMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "harmonyMix", harmonyMixSlider);

    // ── Glide ─────────────────────────────────────────────────────────────
    makeSliderNoBox(glideSlider);
    addAndMakeVisible(glideSlider);
    sectionLabel(glideLabel, "GLIDE (ms)");
    addAndMakeVisible(glideLabel);
    valueLabel(glideValue);
    addAndMakeVisible(glideValue);
    glideAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "glideTime", glideSlider);

    glideModeButton.setClickingTogglesState(true);
    glideModeButton.setButtonText("SMOOTH");
    addAndMakeVisible(glideModeButton);
    glideModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "glideMode", glideModeButton);

    // ── Root buttons ──────────────────────────────────────────────────────
    sectionLabel(rootSectionLabel, "ROOT");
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

    // ── Chord type buttons (grid) ─────────────────────────────────────────
    sectionLabel(chordTypeSectionLabel, "CHORD TYPE");
    addAndMakeVisible(chordTypeSectionLabel);

    addTypeButton.setButtonText("+");
    addTypeButton.onClick = [this] { onAddVoicingType(); };
    addAndMakeVisible(addTypeButton);

    rebuildChordTypeButtons();

    // ── Center: table + action buttons ───────────────────────────────────
    addAndMakeVisible(voicingTable);

    importButton  .setButtonText("IMPORT CSV");  importButton  .onClick = [this] { onImportCSV(); };
    exportButton  .setButtonText("EXPORT CSV");  exportButton  .onClick = [this] { onExportCSV(); };
    copyTypeButton.setButtonText("COPY TYPE");   copyTypeButton.onClick = [this] { onCopyVoicingType(); };
    randomizeButton.setButtonText("RANDOMIZE"); randomizeButton.onClick = [this] { onRandomizeVoicingType(); };
    addAndMakeVisible(importButton);
    addAndMakeVisible(exportButton);
    addAndMakeVisible(copyTypeButton);
    addAndMakeVisible(randomizeButton);

    // ── Per-voice strip ───────────────────────────────────────────────────
    static const char* vn[] = {"V1","V2","V3","V4"};
    for (int v = 0; v < 4; ++v)
    {
        addAndMakeVisible(voiceVU[v]);

        voiceLabel[v].setText(vn[v], juce::dontSendNotification);
        voiceLabel[v].setColour(juce::Label::textColourId, juce::Colour(C::C_ACCENT));
        voiceLabel[v].setFont(juce::Font(juce::FontOptions().withHeight(11.0f).withStyle("Bold")));
        voiceLabel[v].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(voiceLabel[v]);

        makeSliderNoBox(voiceVolSlider[v], true);
        addAndMakeVisible(voiceVolSlider[v]);

        makePan(voicePanSlider[v]);
        addAndMakeVisible(voicePanSlider[v]);

        voicePanLabel[v].setText("PAN", juce::dontSendNotification);
        voicePanLabel[v].setColour(juce::Label::textColourId, juce::Colour(C::C_TEXT_DIM));
        voicePanLabel[v].setFont(juce::Font(juce::FontOptions().withHeight(9.0f)));
        voicePanLabel[v].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(voicePanLabel[v]);

        voiceVolAttachment[v] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, "voice" + juce::String(v) + "Vol", voiceVolSlider[v]);
        voicePanAttachment[v] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, "voice" + juce::String(v) + "Pan", voicePanSlider[v]);
    }

    // ── Right: pitch info ─────────────────────────────────────────────────
    pitchInfoLabel.setText("---\n---", juce::dontSendNotification);
    pitchInfoLabel.setColour(juce::Label::textColourId, juce::Colour(C::C_TEXT_DIM));
    pitchInfoLabel.setFont(juce::Font(juce::FontOptions().withHeight(12.0f)));
    pitchInfoLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(pitchInfoLabel);

    // ── Right: output gain ────────────────────────────────────────────────
    makeSliderNoBox(gainSlider);
    addAndMakeVisible(gainSlider);
    sectionLabel(gainLabel, "OUTPUT GAIN");
    addAndMakeVisible(gainLabel);
    valueLabel(gainValue);
    addAndMakeVisible(gainValue);
    gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "gain", gainSlider);

    addAndMakeVisible(outputVU);

    updateRootButtons();
}

// ─────────────────────────── layout ──────────────────────────────────────────

void CleverVoicingEditor::resized()
{
    auto b = getLocalBounds().reduced(10);
    b.removeFromTop(30); // title bar

    layoutLeft  (b.removeFromLeft(220));
    b.removeFromLeft(8);
    layoutRight (b.removeFromRight(220));
    b.removeFromRight(8);
    layoutCenter(b);
}

void CleverVoicingEditor::layoutLeft(juce::Rectangle<int> a)
{
    a.removeFromTop(28); // panel header

    // VU + Stability side by side
    auto topRow = a.removeFromTop(110);
    inputVU.setBounds(topRow.removeFromLeft(26).reduced(0, 6));
    topRow.removeFromLeft(8);
    // Stability: knob fills square, label+value below
    auto stabArea = topRow;
    int kSide = juce::jmin(stabArea.getWidth(), stabArea.getHeight() - 28);
    int kx = stabArea.getX() + (stabArea.getWidth() - kSide) / 2;
    stabilitySlider.setBounds(kx, stabArea.getY(), kSide, kSide);
    auto slabRow = stabArea.withTop(stabArea.getY() + kSide);
    stabilityLabel.setBounds(slabRow.removeFromLeft(slabRow.getWidth() * 6 / 10));
    stabilityValue.setBounds(slabRow);
    a.removeFromTop(8);

    // Harmony Mix
    {
        auto row = a.removeFromTop(13);
        harmonyMixLabel.setBounds(row.removeFromLeft(row.getWidth() * 7 / 10));
        harmonyMixValue.setBounds(row);
    }
    harmonyMixSlider.setBounds(a.removeFromTop(20));
    a.removeFromTop(8);

    // Glide
    {
        auto row = a.removeFromTop(13);
        glideLabel.setBounds(row.removeFromLeft(row.getWidth() * 7 / 10));
        glideValue.setBounds(row);
    }
    auto gr = a.removeFromTop(20);
    glideSlider.setBounds(gr.removeFromLeft(140));
    gr.removeFromLeft(4);
    glideModeButton.setBounds(gr);
    a.removeFromTop(10);

    // Root
    rootSectionLabel.setBounds(a.removeFromTop(13));
    a.removeFromTop(3);
    auto ra = a.removeFromTop(62);
    auto r1 = ra.removeFromTop(29);
    for (int i = 0;  i < 6;  ++i) rootButtons[i].setBounds(r1.removeFromLeft(36).reduced(1));
    for (int i = 6;  i < 12; ++i) rootButtons[i].setBounds(ra.removeFromLeft(36).reduced(1));
    a.removeFromTop(10);

    // Chord type grid
    chordTypeSectionLabel.setBounds(a.removeFromTop(13));
    a.removeFromTop(3);
    // Reserve space: "+" button on the right of the section label row (already done above)
    // Grid area: remaining space in left panel
    addTypeButton.setBounds(a.removeFromBottom(22).removeFromRight(24).reduced(1));
    chordGridArea = a;
    positionChordTypeButtons();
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

    // Voice strip at bottom (140px)
    auto vs = a.removeFromBottom(140);
    a.removeFromBottom(4);

    // Table fills remaining
    voicingTable.setBounds(a);

    // Voice strip: 4 equal columns
    const int cw = vs.getWidth() / 4;
    for (int v = 0; v < 4; ++v)
    {
        auto col = vs.removeFromLeft(cw).reduced(4, 2);

        // Label at top
        voiceLabel[v].setBounds(col.removeFromTop(18));
        col.removeFromTop(2);

        // Pan at bottom
        voicePanLabel[v] .setBounds(col.removeFromBottom(12));
        voicePanSlider[v].setBounds(col.removeFromBottom(18));
        col.removeFromBottom(4);

        // VU + fader side by side
        auto vuCol = col.removeFromLeft(20);
        voiceVU[v].setBounds(vuCol);
        col.removeFromLeft(4);
        voiceVolSlider[v].setBounds(col);
    }
}

void CleverVoicingEditor::layoutRight(juce::Rectangle<int> a)
{
    a.removeFromTop(28); // panel header

    // 2-octave piano (90px)
    pianoArea = a.removeFromTop(90).reduced(0, 4);
    a.removeFromTop(6);

    // Pitch info (44px)
    pitchInfoLabel.setBounds(a.removeFromTop(44));
    a.removeFromTop(6);

    // Output strip at bottom (60px)
    auto outStrip = a.removeFromBottom(60);
    {
        auto vuC = outStrip.removeFromLeft(26);
        outputVU.setBounds(vuC.reduced(0, 4));
        outStrip.removeFromLeft(6);
        auto row = outStrip.removeFromTop(13);
        gainLabel.setBounds(row.removeFromLeft(row.getWidth() * 7 / 10));
        gainValue.setBounds(row);
        gainSlider.setBounds(outStrip.removeFromTop(20));
    }

    // Chart fills remaining
    chartArea = a.reduced(0, 4);
}

void CleverVoicingEditor::positionChordTypeButtons()
{
    const int n   = chordTypeButtons.size();
    if (n == 0 || chordGridArea.isEmpty()) return;

    const int cols   = 2;
    const int rows   = (n + cols - 1) / cols;
    const int btnH   = juce::jmin(24, chordGridArea.getHeight() / juce::jmax(rows, 1));
    const int btnW   = (chordGridArea.getWidth() - 2) / cols;

    for (int i = 0; i < n; ++i)
    {
        int col = i % cols;
        int row = i / cols;
        chordTypeButtons[i]->setBounds(
            chordGridArea.getX() + col * (btnW + 2),
            chordGridArea.getY() + row * (btnH + 2),
            btnW, btnH);
    }
}

// ─────────────────────────── paint ───────────────────────────────────────────

void CleverVoicingEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(C::C_BG));

    // Title bar
    g.setColour(juce::Colour(C::C_PANEL));
    g.fillRect(0, 0, getWidth(), 30);
    g.setColour(juce::Colour(C::C_ACCENT));
    g.setFont(juce::Font(juce::FontOptions().withHeight(15.0f).withStyle("Bold")));
    g.drawText("CLEVER VOICING", juce::Rectangle<int>(0, 0, getWidth(), 30),
               juce::Justification::centred);
    g.setColour(juce::Colour(C::C_BORDER));
    g.drawHorizontalLine(30, 0.0f, static_cast<float>(getWidth()));

    // Panels
    auto b = getLocalBounds().reduced(10);
    b.removeFromTop(30);
    auto leftR  = b.removeFromLeft(220);
    b.removeFromLeft(8);
    auto rightR = b.removeFromRight(220);
    b.removeFromRight(8);

    drawPanel(g, leftR,  "INPUT & CONTEXT");
    drawPanel(g, rightR, "VISUALIZATION & OUTPUT");
    drawPanel(g, b,      "VOICING MIXER");

    // Piano + chart
    drawTwoOctavePiano(g, pianoArea,
                       lastDetectedMidi > 0.0f
                           ? (static_cast<int>(lastDetectedMidi) % 12) : -1);
    drawVoicingChart(g, chartArea);
}

void CleverVoicingEditor::drawPanel(juce::Graphics& g,
                                     juce::Rectangle<int> r,
                                     const juce::String& title)
{
    g.setColour(juce::Colour(C::C_PANEL));
    g.fillRoundedRectangle(r.toFloat(), 5.0f);
    g.setColour(juce::Colour(C::C_BORDER));
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 5.0f, 1.0f);

    auto hdr = r.removeFromTop(24);
    g.setColour(juce::Colour(C::C_PANEL2));
    g.fillRect(hdr);
    g.setColour(juce::Colour(C::C_ACCENT));
    g.drawHorizontalLine(hdr.getBottom(),
                         static_cast<float>(hdr.getX()),
                         static_cast<float>(hdr.getRight()));
    g.setColour(juce::Colour(C::C_TEXT_DIM));
    g.setFont(juce::Font(juce::FontOptions().withHeight(10.5f)));
    g.drawText(title, hdr, juce::Justification::centred);
}

void CleverVoicingEditor::drawTwoOctavePiano(juce::Graphics& g,
                                              juce::Rectangle<int> r,
                                              int pitchClass)
{
    if (r.isEmpty()) return;

    // 14 white keys (2 octaves)
    static const int wPC[] = {0,2,4,5,7,9,11, 0,2,4,5,7,9,11};
    // Black keys: position after white key index, pitch class
    static const int bAfterW[] = {0,1,3,4,5, 7,8,10,11,12};
    static const int bPCArr[]  = {1,3,6,8,10, 1,3, 6, 8,10};

    const int numW = 14;
    const int ww   = r.getWidth() / numW;
    const int wh   = r.getHeight();
    const int bw   = ww * 6 / 10;
    const int bh   = wh * 62 / 100;
    const int x0   = r.getX();
    const int y0   = r.getY();

    // White keys
    for (int i = 0; i < numW; ++i)
    {
        bool hi = (wPC[i] == pitchClass);
        g.setColour(hi ? juce::Colour(C::C_ACCENT) : juce::Colour(0xffe8e8f5));
        g.fillRoundedRectangle(static_cast<float>(x0 + i * ww + 1),
                               static_cast<float>(y0),
                               static_cast<float>(ww - 2),
                               static_cast<float>(wh), 2.0f);
        g.setColour(juce::Colour(C::C_BORDER));
        g.drawRect(x0 + i * ww, y0, ww, wh);
    }
    // Black keys
    for (int i = 0; i < 10; ++i)
    {
        int  bx = x0 + (bAfterW[i] + 1) * ww - bw / 2;
        bool hi = (bPCArr[i] == pitchClass);
        g.setColour(hi ? juce::Colour(C::C_ACCENT) : juce::Colour(0xff0d0d1c));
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
    g.drawText("VOICING CHART", inner.removeFromTop(14), juce::Justification::centred);

    if (lastDetectedMidi <= 0.0f)
    {
        g.setColour(juce::Colour(C::C_TEXT_DIM));
        g.drawText("sing to see chart", inner, juce::Justification::centred);
        return;
    }

    const float semMin = -14.0f, semMax = 0.0f;
    const int   x0 = inner.getX() + 24;
    const int   x1 = inner.getRight() - 6;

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

    static const juce::Colour vc[] = {
        juce::Colour(0xffff6a00), juce::Colour(0xff00ccff),
        juce::Colour(0xff88ff44), juce::Colour(0xffcc44ff)
    };
    for (int v = 0; v < 4; ++v)
    {
        float offset = processor.getCurrentOffset(v);
        float y = juce::jmap(offset, semMin, semMax,
                             static_cast<float>(inner.getBottom()),
                             static_cast<float>(inner.getY()));
        y = juce::jlimit(static_cast<float>(inner.getY()),
                         static_cast<float>(inner.getBottom()), y);
        float xd = x0 + 8.0f + v * ((x1 - x0 - 16) / 3.0f);

        g.setColour(vc[v].withAlpha(0.2f));
        g.fillEllipse(xd - 8, y - 8, 16, 16);
        g.setColour(vc[v]);
        g.fillEllipse(xd - 5, y - 5, 10, 10);
        g.setColour(juce::Colour(C::C_BG));
        g.drawEllipse(xd - 5, y - 5, 10, 10, 1.0f);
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

    // VU meters
    inputVU.updatePeak(processor.getInputPeak());
    inputVU.tick();
    for (int v = 0; v < 4; ++v)
    {
        voiceVU[v].updatePeak(processor.getVoiceOutPeak(v));
        voiceVU[v].tick();
    }
    outputVU.tick();

    // Root buttons
    if (curRoot != lastRoot)
    {
        lastRoot = curRoot;
        updateRootButtons();
    }

    // Chord type buttons
    if (numTypes != lastNumTypes)
    {
        lastNumTypes = numTypes;
        rebuildChordTypeButtons();
        positionChordTypeButtons();
    }
    if (curType != lastVoicingType)
    {
        lastVoicingType = curType;
        // Update toggle state on chord type buttons
        for (int i = 0; i < chordTypeButtons.size(); ++i)
            chordTypeButtons[i]->setToggleState(i == curType, juce::dontSendNotification);
        voicingTable.setDisplayedType(curType);
    }

    // Slider value labels (formatted, no decimals where not needed)
    stabilityValue.setText(juce::String(static_cast<int>(
        stabilitySlider.getValue())), juce::dontSendNotification);
    harmonyMixValue.setText(juce::String(harmonyMixSlider.getValue(), 2),
                             juce::dontSendNotification);
    glideValue.setText(juce::String(static_cast<int>(glideSlider.getValue())) + " ms",
                        juce::dontSendNotification);
    gainValue.setText(juce::String(gainSlider.getValue(), 1) + " dB",
                       juce::dontSendNotification);

    // Pitch info + chart repaint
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

void CleverVoicingEditor::selectChordType(int idx)
{
    processor.apvts().getParameter("voicingType")->setValueNotifyingHost(
        processor.apvts().getParameter("voicingType")->convertTo0to1(
            static_cast<float>(idx)));
    voicingTable.setDisplayedType(idx);
    for (int i = 0; i < chordTypeButtons.size(); ++i)
        chordTypeButtons[i]->setToggleState(i == idx, juce::dontSendNotification);
}

void CleverVoicingEditor::rebuildChordTypeButtons()
{
    chordTypeButtons.clear();
    auto& vm  = processor.getVoicingMatrix();
    int   cur = lastVoicingType;

    for (int t = 0; t < vm.getNumTypes(); ++t)
    {
        auto* btn = new juce::TextButton(juce::String(vm.getTypeName(t)));
        btn->setClickingTogglesState(false);
        btn->setToggleState(t == cur, juce::dontSendNotification);
        const int ti = t;
        btn->onClick = [this, ti] { selectChordType(ti); };
        addAndMakeVisible(btn);
        chordTypeButtons.add(btn);
    }
}

// ─────────────────────────── chord type actions ───────────────────────────────

void CleverVoicingEditor::onAddVoicingType()
{
    auto* dlg = new juce::AlertWindow("New Chord Type", "Name:", juce::AlertWindow::NoIcon);
    dlg->addTextEditor("name", "");
    dlg->addButton("Add",    1, juce::KeyPress(juce::KeyPress::returnKey));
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
                        rebuildChordTypeButtons();
                        positionChordTypeButtons();
                        selectChordType(idx);
                    }
                }
            }
        }), true);
}

void CleverVoicingEditor::onCopyVoicingType()
{
    auto& vm  = processor.getVoicingMatrix();
    int   src = lastVoicingType;
    if (src < 0 || vm.getNumTypes() >= VoicingMatrix::MAX_TYPES) return;
    vm.addType(vm.getTypeName(src) + " copy");
    int dst = vm.getNumTypes() - 1;
    for (int i = 0; i < VoicingMatrix::NUM_INTERVALS; ++i)
        for (int v = 0; v < VoicingMatrix::NUM_VOICES; ++v)
            vm.setOffset(dst, i, v, vm.getOffset(src, i, v));
    processor.voicingMatrixChanged();
    rebuildChordTypeButtons();
    positionChordTypeButtons();
    selectChordType(dst);
}

void CleverVoicingEditor::onRandomizeVoicingType()
{
    auto& vm  = processor.getVoicingMatrix();
    int   idx = lastVoicingType;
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
                juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                    "Import Error", "Could not parse the CSV file.");
                return;
            }
            rebuildChordTypeButtons();
            positionChordTypeButtons();
            voicingTable.refresh();
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,
                "Import", "Voicing matrix imported.");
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
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,
                "Export", "Saved to:\n" + f.getFullPathName());
        });
}
