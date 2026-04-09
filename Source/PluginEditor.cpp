#include "PluginEditor.h"
#include <algorithm>

// ─────────────────────────── vintage colour palette ──────────────────────────
namespace P
{
    static const juce::Colour body      { 0xffc0bdb4 };   // warm gray chassis
    static const juce::Colour panel     { 0xffb2afa6 };   // panel inset
    static const juce::Colour panelDark { 0xff8a877e };   // deep inset
    static const juce::Colour border    { 0xff7a7770 };
    static const juce::Colour text      { 0xff161210 };   // near-black
    static const juce::Colour textDim   { 0xff4a4640 };
    static const juce::Colour accent    { 0xff3a6090 };   // steel blue
    static const juce::Colour accentBrt { 0xff5a80b0 };
    static const juce::Colour btnFace   { 0xff9a9690 };
    static const juce::Colour btnOn     { 0xff3a6090 };
    static const juce::Colour btnOnTxt  { 0xfff0eee8 };
    static const juce::Colour btnOffTxt { 0xff282420 };
    static const juce::Colour tableEven { 0xffd8d4cb };
    static const juce::Colour tableOdd  { 0xffccc8bf };
    static const juce::Colour tableHdr  { 0xff9a9690 };
    static const juce::Colour tableAcc  { 0xff3a6090 };
    static const juce::Colour tableTxt  { 0xff161210 };
}

// ─────────────────────────── helper: style a slider ──────────────────────────
static void styleSliderH(juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 16);
    s.setColour(juce::Slider::trackColourId,              P::accent);
    s.setColour(juce::Slider::backgroundColourId,         P::panelDark);
    s.setColour(juce::Slider::thumbColourId,              P::btnFace);
    s.setColour(juce::Slider::textBoxTextColourId,        P::text);
    s.setColour(juce::Slider::textBoxBackgroundColourId,  P::panel);
    s.setColour(juce::Slider::textBoxOutlineColourId,     P::border);
    l.setText(name, juce::dontSendNotification);
    l.setColour(juce::Label::textColourId, P::textDim);
    l.setFont(juce::Font(juce::FontOptions().withHeight(10.5f)));
    l.setJustificationType(juce::Justification::centredLeft);
}

static void styleSliderV(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::LinearVertical);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 38, 14);
    s.setColour(juce::Slider::trackColourId,             P::accent);
    s.setColour(juce::Slider::backgroundColourId,        P::panelDark);
    s.setColour(juce::Slider::thumbColourId,             P::btnFace);
    s.setColour(juce::Slider::textBoxTextColourId,       P::text);
    s.setColour(juce::Slider::textBoxBackgroundColourId, P::panel);
    s.setColour(juce::Slider::textBoxOutlineColourId,    P::border);
}

static void styleRotary(juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 36, 14);
    s.setColour(juce::Slider::rotarySliderFillColourId,   P::accent);
    s.setColour(juce::Slider::rotarySliderOutlineColourId,P::panelDark);
    s.setColour(juce::Slider::thumbColourId,              P::btnFace);
    s.setColour(juce::Slider::textBoxTextColourId,        P::text);
    s.setColour(juce::Slider::textBoxBackgroundColourId,  juce::Colours::transparentBlack);
    s.setColour(juce::Slider::textBoxOutlineColourId,     juce::Colours::transparentBlack);
    l.setText(name, juce::dontSendNotification);
    l.setColour(juce::Label::textColourId, P::textDim);
    l.setFont(juce::Font(juce::FontOptions().withHeight(10.5f)));
    l.setJustificationType(juce::Justification::centred);
}

static void styleMiniPan(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    s.setColour(juce::Slider::trackColourId,      P::accent);
    s.setColour(juce::Slider::backgroundColourId, P::panelDark);
    s.setColour(juce::Slider::thumbColourId,      P::btnFace);
}

static void styleButton(juce::TextButton& b, const juce::String& txt)
{
    b.setButtonText(txt);
    b.setColour(juce::TextButton::buttonColourId,   P::btnFace);
    b.setColour(juce::TextButton::buttonOnColourId, P::btnOn);
    b.setColour(juce::TextButton::textColourOffId,  P::btnOffTxt);
    b.setColour(juce::TextButton::textColourOnId,   P::btnOnTxt);
}

// ─────────────────────────── constructor ─────────────────────────────────────

CleverVoicingEditor::CleverVoicingEditor(CleverVoicingProcessor& p)
    : AudioProcessorEditor(&p), processor(p), voicingTable(p.getVoicingMatrix())
{
    setSize(980, 580);
    buildUI();

    voicingTable.onMatrixChanged = [this]
    {
        processor.voicingMatrixChanged();
    };

    startTimerHz(20);
}

CleverVoicingEditor::~CleverVoicingEditor()
{
    stopTimer();
}

// ─────────────────────────── build UI ────────────────────────────────────────

void CleverVoicingEditor::buildUI()
{
    auto& apvts = processor.apvts();

    // ── VU meter (input) ──────────────────────────────────────────────────
    addAndMakeVisible(inputVU);
    inputVULabel.setText("IN", juce::dontSendNotification);
    inputVULabel.setColour(juce::Label::textColourId, P::textDim);
    inputVULabel.setFont(juce::Font(juce::FontOptions().withHeight(9.0f)));
    inputVULabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(inputVULabel);

    // ── Stability (rotary) ────────────────────────────────────────────────
    styleRotary(stabilitySlider, stabilityLabel, "STABILITY");
    stabilitySlider.setRange(0, 4, 1);
    addAndMakeVisible(stabilitySlider);
    addAndMakeVisible(stabilityLabel);
    stabilityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "stability", stabilitySlider);

    // ── Harmony Mix ───────────────────────────────────────────────────────
    styleSliderH(harmonyMixSlider, harmonyMixLabel, "HARMONY MIX");
    addAndMakeVisible(harmonyMixSlider);
    addAndMakeVisible(harmonyMixLabel);
    harmonyMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "harmonyMix", harmonyMixSlider);

    // ── Glide ─────────────────────────────────────────────────────────────
    styleSliderH(glideSlider, glideLabel, "GLIDE (ms)");
    addAndMakeVisible(glideSlider);
    addAndMakeVisible(glideLabel);
    glideAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "glideTime", glideSlider);

    glideModeButton.setClickingTogglesState(true);
    styleButton(glideModeButton, "SMOOTH");
    addAndMakeVisible(glideModeButton);
    glideModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "glideMode", glideModeButton);

    // ── Root buttons ──────────────────────────────────────────────────────
    rootSectionLabel.setText("ROOT", juce::dontSendNotification);
    rootSectionLabel.setColour(juce::Label::textColourId, P::textDim);
    rootSectionLabel.setFont(juce::Font(juce::FontOptions().withHeight(9.5f)));
    addAndMakeVisible(rootSectionLabel);

    static const char* noteNames[] = {"C","C#","D","D#","E","F","F#","G","Ab","A","Bb","B"};
    for (int i = 0; i < 12; ++i)
    {
        rootButtons[i].setClickingTogglesState(false);
        styleButton(rootButtons[i], noteNames[i]);
        addAndMakeVisible(rootButtons[i]);

        const int ni = i;
        rootButtons[i].onClick = [this, ni]
        {
            processor.apvts().getParameter("root")->setValueNotifyingHost(
                processor.apvts().getParameter("root")->convertTo0to1(
                    static_cast<float>(ni)));
        };
    }

    // ── Chord type combo + "+" ────────────────────────────────────────────
    chordTypeSectionLabel.setText("CHORD TYPE", juce::dontSendNotification);
    chordTypeSectionLabel.setColour(juce::Label::textColourId, P::textDim);
    chordTypeSectionLabel.setFont(juce::Font(juce::FontOptions().withHeight(9.5f)));
    addAndMakeVisible(chordTypeSectionLabel);

    voicingTypeCombo.setColour(juce::ComboBox::backgroundColourId, P::panel);
    voicingTypeCombo.setColour(juce::ComboBox::textColourId,       P::text);
    voicingTypeCombo.setColour(juce::ComboBox::outlineColourId,    P::border);
    voicingTypeCombo.setColour(juce::ComboBox::arrowColourId,      P::accent);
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

    styleButton(addTypeButton, "+");
    addTypeButton.onClick = [this] { onAddVoicingType(); };
    addAndMakeVisible(addTypeButton);

    // ── Center: table ─────────────────────────────────────────────────────
    addAndMakeVisible(voicingTable);

    // ── Center: action buttons ────────────────────────────────────────────
    styleButton(importButton,   "IMPORT CSV");
    styleButton(exportButton,   "EXPORT CSV");
    styleButton(copyTypeButton, "COPY TYPE");
    styleButton(randomizeButton,"RANDOMIZE");
    importButton.onClick    = [this] { onImportCSV(); };
    exportButton.onClick    = [this] { onExportCSV(); };
    copyTypeButton.onClick  = [this] { onCopyVoicingType(); };
    randomizeButton.onClick = [this] { onRandomizeVoicingType(); };
    addAndMakeVisible(importButton);
    addAndMakeVisible(exportButton);
    addAndMakeVisible(copyTypeButton);
    addAndMakeVisible(randomizeButton);

    // ── Center: per-voice faders + pan ────────────────────────────────────
    static const char* vn[] = {"V1","V2","V3","V4"};
    for (int v = 0; v < 4; ++v)
    {
        voiceLabel[v].setText(vn[v], juce::dontSendNotification);
        voiceLabel[v].setColour(juce::Label::textColourId, P::accent);
        voiceLabel[v].setFont(juce::Font(juce::FontOptions().withHeight(11.0f).withStyle("Bold")));
        voiceLabel[v].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(voiceLabel[v]);

        styleSliderV(voiceVolSlider[v]);
        addAndMakeVisible(voiceVolSlider[v]);

        styleMiniPan(voicePanSlider[v]);
        addAndMakeVisible(voicePanSlider[v]);

        voicePanLabel[v].setText("PAN", juce::dontSendNotification);
        voicePanLabel[v].setColour(juce::Label::textColourId, P::textDim);
        voicePanLabel[v].setFont(juce::Font(juce::FontOptions().withHeight(9.0f)));
        voicePanLabel[v].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(voicePanLabel[v]);

        voiceVolAttachment[v] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, "voice" + juce::String(v) + "Vol", voiceVolSlider[v]);
        voicePanAttachment[v] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, "voice" + juce::String(v) + "Pan", voicePanSlider[v]);
    }

    // ── Right: pitch info label ───────────────────────────────────────────
    pitchInfoLabel.setText("INPUT: ---\nINTERVAL: ---", juce::dontSendNotification);
    pitchInfoLabel.setColour(juce::Label::textColourId,       P::text);
    pitchInfoLabel.setColour(juce::Label::backgroundColourId, P::panelDark);
    pitchInfoLabel.setFont(juce::Font(juce::FontOptions().withHeight(11.0f)));
    pitchInfoLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(pitchInfoLabel);

    // ── Right: output gain ────────────────────────────────────────────────
    styleSliderH(gainSlider, gainLabel, "OUTPUT GAIN");
    addAndMakeVisible(gainSlider);
    addAndMakeVisible(gainLabel);
    gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "gain", gainSlider);

    // ── Right: output VU ──────────────────────────────────────────────────
    addAndMakeVisible(outputVU);
    outputVULabel.setText("OUT", juce::dontSendNotification);
    outputVULabel.setColour(juce::Label::textColourId, P::textDim);
    outputVULabel.setFont(juce::Font(juce::FontOptions().withHeight(9.0f)));
    outputVULabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(outputVULabel);

    updateRootButtons();
}

// ─────────────────────────── layout ──────────────────────────────────────────

void CleverVoicingEditor::resized()
{
    auto b = getLocalBounds().reduced(8);
    layoutLeft  (b.removeFromLeft(210));
    b.removeFromLeft(6);
    layoutRight(b.removeFromRight(220));
    b.removeFromRight(6);
    layoutCenter(b);
}

void CleverVoicingEditor::layoutLeft(juce::Rectangle<int> a)
{
    a.removeFromTop(22); // section header space

    // VU + stability side by side
    auto topRow = a.removeFromTop(100);
    auto vuCol  = topRow.removeFromLeft(36);
    inputVU.setBounds(vuCol.removeFromTop(86));
    inputVULabel.setBounds(vuCol);
    topRow.removeFromLeft(6);
    // Stability rotary
    stabilitySlider.setBounds(topRow.removeFromTop(64));
    stabilityLabel .setBounds(topRow.removeFromTop(14));
    a.removeFromTop(8);

    // Harmony mix
    harmonyMixLabel .setBounds(a.removeFromTop(13));
    harmonyMixSlider.setBounds(a.removeFromTop(22));
    a.removeFromTop(6);

    // Glide
    glideLabel.setBounds(a.removeFromTop(13));
    auto glideRow = a.removeFromTop(22);
    glideSlider.setBounds(glideRow.removeFromLeft(130));
    glideRow.removeFromLeft(4);
    glideModeButton.setBounds(glideRow);
    a.removeFromTop(10);

    // Root
    rootSectionLabel.setBounds(a.removeFromTop(13));
    a.removeFromTop(2);
    auto rootArea = a.removeFromTop(60);
    auto r1 = rootArea.removeFromTop(28);
    auto r2 = rootArea;
    for (int i = 0; i < 6; ++i)
        rootButtons[i].setBounds(r1.removeFromLeft(34).reduced(1));
    for (int i = 6; i < 12; ++i)
        rootButtons[i].setBounds(r2.removeFromLeft(34).reduced(1));
    a.removeFromTop(10);

    // Chord type
    chordTypeSectionLabel.setBounds(a.removeFromTop(13));
    a.removeFromTop(2);
    auto ctRow = a.removeFromTop(24);
    voicingTypeCombo.setBounds(ctRow.removeFromLeft(148).reduced(0, 1));
    ctRow.removeFromLeft(4);
    addTypeButton.setBounds(ctRow.reduced(0, 1));
}

void CleverVoicingEditor::layoutCenter(juce::Rectangle<int> a)
{
    a.removeFromTop(22); // section header

    // Action buttons bar (top)
    auto btnRow = a.removeFromTop(24);
    importButton   .setBounds(btnRow.removeFromLeft(94).reduced(1));
    exportButton   .setBounds(btnRow.removeFromLeft(94).reduced(1));
    copyTypeButton .setBounds(btnRow.removeFromLeft(84).reduced(1));
    randomizeButton.setBounds(btnRow.removeFromLeft(84).reduced(1));
    a.removeFromTop(4);

    // Voice strip (bottom, 108px)
    auto voiceStrip = a.removeFromBottom(108);
    a.removeFromBottom(4);

    // Table fills remaining
    voicingTable.setBounds(a);

    // Voice strip: 4 equal columns
    const int cw = voiceStrip.getWidth() / 4;
    for (int v = 0; v < 4; ++v)
    {
        auto col = voiceStrip.removeFromLeft(cw).reduced(4, 2);
        voiceLabel[v].setBounds(col.removeFromTop(16));
        col.removeFromTop(2);
        // Pan at bottom
        voicePanLabel[v] .setBounds(col.removeFromBottom(12));
        voicePanSlider[v].setBounds(col.removeFromBottom(16));
        col.removeFromBottom(2);
        // Vertical fader fills the rest
        voiceVolSlider[v].setBounds(col);
    }
}

void CleverVoicingEditor::layoutRight(juce::Rectangle<int> a)
{
    a.removeFromTop(22); // section header

    // Piano keyboard (70px)
    pianoArea = a.removeFromTop(70).reduced(0, 4);
    a.removeFromTop(4);

    // Pitch info label (40px)
    pitchInfoLabel.setBounds(a.removeFromTop(40));
    a.removeFromTop(4);

    // Voicing chart (takes most of remaining space minus output strip)
    auto outputStrip = a.removeFromBottom(80);
    chartArea = a.reduced(0, 4);

    // Output strip: VU + gain
    auto vuCol2 = outputStrip.removeFromLeft(36);
    outputVU.setBounds(vuCol2.removeFromTop(66));
    outputVULabel.setBounds(vuCol2);
    outputStrip.removeFromLeft(6);
    gainLabel .setBounds(outputStrip.removeFromTop(13));
    gainSlider.setBounds(outputStrip.removeFromTop(22));
}

// ─────────────────────────── paint ───────────────────────────────────────────

void CleverVoicingEditor::paint(juce::Graphics& g)
{
    // Body
    g.fillAll(P::body);

    auto b = getLocalBounds().reduced(8);

    // Left panel
    auto leftR  = b.removeFromLeft(210);
    drawSectionHeader(g, leftR.removeFromTop(22), "INPUT & CONTEXT");
    drawPanelInset(g, leftR);

    b.removeFromLeft(6);
    auto rightR = b.removeFromRight(220);
    drawSectionHeader(g, rightR.removeFromTop(22), "VISUALIZATION & OUTPUT");
    drawPanelInset(g, rightR);

    b.removeFromRight(6);
    drawSectionHeader(g, b.removeFromTop(22), "VOICING MIXER");
    drawPanelInset(g, b);

    // Piano keyboard
    drawPianoOctave(g, pianoArea, lastDetectedMidi > 0.0f
                                  ? (static_cast<int>(lastDetectedMidi) % 12)
                                  : -1);

    // Voicing chart
    drawVoicingChart(g, chartArea);

    // Voice strip divider in center panel
    g.setColour(P::border.withAlpha(0.5f));
    g.drawHorizontalLine(getHeight() - 8 - 108, 224.0f, static_cast<float>(getWidth() - 228));
}

void CleverVoicingEditor::drawSectionHeader(juce::Graphics& g,
                                             juce::Rectangle<int> r,
                                             const juce::String& title)
{
    g.setColour(P::panelDark);
    g.fillRoundedRectangle(r.toFloat(), 3.0f);
    g.setColour(P::border);
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 3.0f, 1.0f);
    g.setColour(P::btnOnTxt);
    g.setFont(juce::Font(juce::FontOptions().withHeight(11.0f).withStyle("Bold")));
    g.drawText(title, r, juce::Justification::centred);
}

void CleverVoicingEditor::drawPanelInset(juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setColour(P::panelDark.withAlpha(0.3f));
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 3.0f, 1.0f);
}

void CleverVoicingEditor::drawPianoOctave(juce::Graphics& g,
                                           juce::Rectangle<int> r,
                                           int pitchClass)
{
    // 7 white keys
    static const int wPC[] = {0, 2, 4, 5, 7, 9, 11};
    // Black key: {afterWhiteIdx, pitchClass}
    static const int bAfter[] = {0, 1, 3, 4, 5};
    static const int bPC[]    = {1, 3, 6, 8, 10};

    const int ww = r.getWidth() / 7;
    const int wh = r.getHeight();
    const int bw = ww * 6 / 10;
    const int bh = wh * 6 / 10;
    const int x0 = r.getX();
    const int y0 = r.getY();

    // White keys
    for (int i = 0; i < 7; ++i)
    {
        bool hi = (wPC[i] == pitchClass);
        g.setColour(hi ? juce::Colour(P::accentBrt) : juce::Colours::white);
        g.fillRect(x0 + i * ww + 1, y0, ww - 2, wh);
        g.setColour(P::panelDark);
        g.drawRect(x0 + i * ww, y0, ww, wh);
    }
    // Black keys
    for (int i = 0; i < 5; ++i)
    {
        int bx  = x0 + (bAfter[i] + 1) * ww - bw / 2;
        bool hi = (bPC[i] == pitchClass);
        g.setColour(hi ? P::accent : juce::Colour(0xff222222));
        g.fillRect(bx, y0, bw, bh);
        g.setColour(P::panelDark);
        g.drawRect(bx, y0, bw, bh);
    }

    // Label
    g.setColour(P::textDim);
    g.setFont(juce::Font(juce::FontOptions().withHeight(9.0f)));
    g.drawText("VOICING DISPLAY", r.withTop(r.getBottom() - 12),
               juce::Justification::centred);
}

void CleverVoicingEditor::drawVoicingChart(juce::Graphics& g, juce::Rectangle<int> r)
{
    if (r.isEmpty()) return;

    g.setColour(P::panelDark.withAlpha(0.4f));
    g.fillRect(r);
    g.setColour(P::border.withAlpha(0.6f));
    g.drawRect(r);

    g.setColour(P::textDim);
    g.setFont(juce::Font(juce::FontOptions().withHeight(9.5f)));
    g.drawText("VOICING CHART", r.removeFromTop(14), juce::Justification::centred);

    if (lastDetectedMidi <= 0.0f) return;

    // Show 4 voice offsets as horizontal tick marks on a semitone axis
    // Range: -14 to 0 semitones
    const float semMin = -14.0f, semMax = 0.0f;
    const int  h = r.getHeight();
    const int  x0 = r.getX() + 20;
    const int  x1 = r.getRight() - 8;

    // Axis
    g.setColour(P::border);
    g.drawVerticalLine(x0, static_cast<float>(r.getY()), static_cast<float>(r.getBottom()));

    // Tick marks at 0, -3, -7, -12
    static const int ticks[] = {0, -3, -7, -12};
    for (int t : ticks)
    {
        float y = juce::jmap(static_cast<float>(t), semMin, semMax,
                             static_cast<float>(r.getBottom()),
                             static_cast<float>(r.getY()));
        g.setColour(P::border.withAlpha(0.5f));
        g.drawHorizontalLine(static_cast<int>(y), static_cast<float>(x0),
                             static_cast<float>(x1));
        g.setColour(P::textDim);
        g.setFont(juce::Font(juce::FontOptions().withHeight(8.0f)));
        g.drawText(juce::String(t), x0 - 20, static_cast<int>(y) - 5, 18, 10,
                   juce::Justification::centredRight);
    }

    // Voice dots
    static const juce::Colour voiceCols[] = {
        juce::Colour(0xffcc4444), juce::Colour(0xff44aacc),
        juce::Colour(0xff44cc66), juce::Colour(0xffccaa22)
    };
    for (int v = 0; v < 4; ++v)
    {
        float offset = processor.getCurrentOffset(v);
        float norm   = juce::jlimit(0.0f, 1.0f,
                                    juce::jmap(offset, semMin, semMax, 0.0f, 1.0f));
        float y = r.getY() + norm * h;
        float xDot = x0 + 8.0f + v * ((x1 - x0 - 16) / 3.0f);

        g.setColour(voiceCols[v]);
        g.fillEllipse(xDot - 5, y - 5, 10, 10);
        g.setColour(P::panelDark);
        g.drawEllipse(xDot - 5, y - 5, 10, 10, 1.0f);

        g.setColour(voiceCols[v]);
        g.setFont(juce::Font(juce::FontOptions().withHeight(8.0f)));
        g.drawText("V" + juce::String(v + 1), static_cast<int>(xDot) - 8,
                   static_cast<int>(y) + 6, 16, 10, juce::Justification::centred);
    }
}

// ─────────────────────────── timer ───────────────────────────────────────────

void CleverVoicingEditor::timerCallback()
{
    auto& apvts  = processor.apvts();
    int curRoot  = static_cast<int>(apvts.getRawParameterValue("root")->load());
    int curType  = static_cast<int>(apvts.getRawParameterValue("voicingType")->load());
    int numTypes = processor.getVoicingMatrix().getNumTypes();
    float midi   = processor.getLastDetectedMidi();

    // VU meters
    inputVU .updatePeak(processor.getInputPeak());
    inputVU .tick();
    outputVU.tick(); // output VU: not currently connected to output level (future)

    if (curRoot != lastRoot)
    {
        lastRoot = curRoot;
        updateRootButtons();
    }
    if (numTypes != lastNumTypes)
    {
        lastNumTypes = numTypes;
        rebuildVoicingCombo();
    }
    if (curType != lastVoicingType)
    {
        lastVoicingType = curType;
        voicingTypeCombo.setSelectedItemIndex(curType, juce::dontSendNotification);
        voicingTable.setDisplayedType(curType);
    }

    // Pitch info + chart repaint
    if (midi != lastDetectedMidi)
    {
        lastDetectedMidi = midi;
        repaint(); // re-draws piano + chart

        if (midi > 0.0f)
        {
            static const char* nn[] = {"C","C#","D","D#","E","F","F#","G","Ab","A","Bb","B"};
            int midiInt  = static_cast<int>(midi);
            int octave   = midiInt / 12 - 1;
            int pc       = midiInt % 12;
            int root     = curRoot;
            int interval = (pc - root + 12) % 12;

            static const char* intNames[] = {"R","b9","2/9","#9/b3","3","4",
                                              "#4/b5","5","#5/b13","6","b7","maj7"};
            pitchInfoLabel.setText(
                "INPUT: " + juce::String(nn[pc]) + juce::String(octave) +
                "  (midi " + juce::String(midiInt) + ")\n" +
                "INTERVAL: " + juce::String(interval) + " \xe2\x86\x92 " + intNames[interval],
                juce::dontSendNotification);
            pitchInfoLabel.setColour(juce::Label::textColourId, P::text);
        }
        else
        {
            pitchInfoLabel.setText("INPUT: ---\nINTERVAL: ---", juce::dontSendNotification);
            pitchInfoLabel.setColour(juce::Label::textColourId, P::textDim);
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
    int newSel = juce::jlimit(0, juce::jmax(0, vm.getNumTypes() - 1), sel);
    voicingTypeCombo.setSelectedItemIndex(newSel, juce::dontSendNotification);
    voicingTable.setDisplayedType(newSel);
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

    std::string newName = vm.getTypeName(src) + " (copy)";
    vm.addType(newName);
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
        for (int v = 0; v < 4; ++v)
            vals[v] = -(rng.nextInt(13) + 1);   // -1 to -13
        std::sort(vals, vals + 4, std::greater<int>()); // descending (V1 closest to input)
        for (int v = 0; v < 4; ++v)
            vm.setOffset(idx, i, v, vals[v]);
    }
    processor.voicingMatrixChanged();
    voicingTable.refresh();
}

// ─────────────────────────── CSV ─────────────────────────────────────────────

void CleverVoicingEditor::onImportCSV()
{
    auto chooser = std::make_shared<juce::FileChooser>(
        "Import Voicing CSV",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory), "*.csv");

    chooser->launchAsync(juce::FileBrowserComponent::openMode |
                         juce::FileBrowserComponent::canSelectFiles,
        [this, chooser](const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (!f.existsAsFile()) return;
            if (!processor.importVoicingCSV(f.loadFileAsString())) {
                juce::AlertWindow::showMessageBoxAsync(
                    juce::AlertWindow::WarningIcon, "Import Error",
                    "Could not parse the CSV file.");
                return;
            }
            rebuildVoicingCombo();
            voicingTable.refresh();
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::InfoIcon, "Import", "Voicing matrix imported.");
        });
}

void CleverVoicingEditor::onExportCSV()
{
    auto chooser = std::make_shared<juce::FileChooser>(
        "Export Voicing CSV",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
            .getChildFile("CleverVoicing_export.csv"), "*.csv");

    chooser->launchAsync(juce::FileBrowserComponent::saveMode |
                         juce::FileBrowserComponent::canSelectFiles,
        [this, chooser](const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File{}) return;
            f.withFileExtension(".csv").replaceWithText(processor.exportVoicingCSV());
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::InfoIcon, "Export",
                "Saved to:\n" + f.getFullPathName());
        });
}
