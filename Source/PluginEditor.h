#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "VoicingTableEditor.h"
#include "VUMeterComponent.h"

/**
 * Main plugin GUI  — vintage hardware style, 980 × 580
 *
 * ┌────────────────────────┬──────────────────────────────┬──────────────────┐
 * │  INPUT & CONTEXT       │  VOICING MIXER               │  VIZ & OUTPUT    │
 * │  VU meter              │  Table 4×12                  │  Piano keyboard  │
 * │  Stability knob        │  [Save][Copy][Randomize]     │  Voicing chart   │
 * │  Harmony Mix slider    │  V1-V4 faders + pan knobs    │  Input/Interval  │
 * │  Root buttons          │                              │  Output gain/VU  │
 * │  Chord type            │                              │                  │
 * └────────────────────────┴──────────────────────────────┴──────────────────┘
 */
class CleverVoicingEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit CleverVoicingEditor(CleverVoicingProcessor&);
    ~CleverVoicingEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // ── Timer ─────────────────────────────────────────────────────────────
    void timerCallback() override;

    // ── Build & layout ────────────────────────────────────────────────────
    void buildUI();
    void layoutLeft  (juce::Rectangle<int>);
    void layoutCenter(juce::Rectangle<int>);
    void layoutRight (juce::Rectangle<int>);

    // ── Drawing helpers ───────────────────────────────────────────────────
    void drawSectionHeader(juce::Graphics&, juce::Rectangle<int>, const juce::String&);
    void drawPianoOctave  (juce::Graphics&, juce::Rectangle<int>, int pitchClass);
    void drawVoicingChart (juce::Graphics&, juce::Rectangle<int>);
    void drawPanelInset   (juce::Graphics&, juce::Rectangle<int>);

    // ── State updates ─────────────────────────────────────────────────────
    void updateRootButtons();
    void rebuildVoicingCombo();
    void onImportCSV();
    void onExportCSV();
    void onAddVoicingType();
    void onCopyVoicingType();
    void onRandomizeVoicingType();

    // ── Processor ref ─────────────────────────────────────────────────────
    CleverVoicingProcessor& processor;

    // ═══ LEFT PANEL — INPUT & CONTEXT ═════════════════════════════════════
    VUMeterComponent inputVU;
    juce::Label      inputVULabel;

    juce::Slider     stabilitySlider;
    juce::Label      stabilityLabel;

    juce::Slider     harmonyMixSlider;
    juce::Label      harmonyMixLabel;

    juce::Slider     glideSlider;
    juce::Label      glideLabel;
    juce::TextButton glideModeButton;

    juce::Label      rootSectionLabel;
    juce::TextButton rootButtons[12];

    juce::Label      chordTypeSectionLabel;
    juce::ComboBox   voicingTypeCombo;
    juce::TextButton addTypeButton;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        stabilityAttachment, harmonyMixAttachment, glideAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        glideModeAttachment;

    // ═══ CENTER PANEL — VOICING MIXER ═════════════════════════════════════
    VoicingTableEditor voicingTable;

    juce::TextButton importButton, exportButton;
    juce::TextButton copyTypeButton, randomizeButton;

    // Per-voice fader + pan
    juce::Label  voiceLabel[4];
    juce::Slider voiceVolSlider[4];   // vertical fader
    juce::Slider voicePanSlider[4];   // horizontal mini-slider
    juce::Label  voicePanLabel[4];

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        voiceVolAttachment[4], voicePanAttachment[4];

    // ═══ RIGHT PANEL — VIZ & OUTPUT ═══════════════════════════════════════
    juce::Label      pitchInfoLabel;   // "INPUT: E4   INTERVAL: 4 → 3M"
    juce::Rectangle<int> pianoArea;   // stored for paint()
    juce::Rectangle<int> chartArea;

    juce::Slider     gainSlider;
    juce::Label      gainLabel;
    VUMeterComponent outputVU;
    juce::Label      outputVULabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        gainAttachment;

    // ═══ Change tracking ══════════════════════════════════════════════════
    int   lastRoot        = -1;
    int   lastVoicingType = -1;
    int   lastNumTypes    = -1;
    float lastDetectedMidi = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleverVoicingEditor)
};
