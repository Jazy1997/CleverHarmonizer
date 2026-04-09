#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "VoicingTableEditor.h"
#include "VUMeterComponent.h"
#include "SerumLAF.h"

/**
 * Main plugin GUI  — Serum-style dark UI, 1020 × 600
 *
 * ┌──────────────────────┬──────────────────────────────┬──────────────────┐
 * │  INPUT & CONTEXT     │  VOICING MIXER               │  VISUALIZATION   │
 * │  VU / Stability      │  Table 4×12                  │  Piano keyboard  │
 * │  Harmony Mix / Glide │  Action buttons              │  Voicing chart   │
 * │  Root selector       │  V1-V4 faders + pan          │  Pitch info      │
 * │  Chord type          │                              │  Output gain/VU  │
 * └──────────────────────┴──────────────────────────────┴──────────────────┘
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
    void timerCallback() override;

    void buildUI();
    void layoutLeft  (juce::Rectangle<int>);
    void layoutCenter(juce::Rectangle<int>);
    void layoutRight (juce::Rectangle<int>);

    void drawPanel       (juce::Graphics&, juce::Rectangle<int>, const juce::String&);
    void drawPianoOctave (juce::Graphics&, juce::Rectangle<int>, int pitchClass);
    void drawVoicingChart(juce::Graphics&, juce::Rectangle<int>);

    void updateRootButtons();
    void rebuildVoicingCombo();
    void onImportCSV();
    void onExportCSV();
    void onAddVoicingType();
    void onCopyVoicingType();
    void onRandomizeVoicingType();

    CleverVoicingProcessor& processor;
    SerumLAF                laf;

    // ═══ LEFT ════════════════════════════════════════════════════════════
    VUMeterComponent inputVU;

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

    // ═══ CENTER ══════════════════════════════════════════════════════════
    VoicingTableEditor voicingTable;

    juce::TextButton importButton, exportButton, copyTypeButton, randomizeButton;

    juce::Label  voiceLabel[4];
    juce::Slider voiceVolSlider[4];
    juce::Slider voicePanSlider[4];
    juce::Label  voicePanLabel[4];

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        voiceVolAttachment[4], voicePanAttachment[4];

    // ═══ RIGHT ═══════════════════════════════════════════════════════════
    juce::Label      pitchInfoLabel;
    juce::Rectangle<int> pianoArea;
    juce::Rectangle<int> chartArea;

    juce::Slider     gainSlider;
    juce::Label      gainLabel;
    VUMeterComponent outputVU;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        gainAttachment;

    // ═══ State ═══════════════════════════════════════════════════════════
    int   lastRoot         = -1;
    int   lastVoicingType  = -1;
    int   lastNumTypes     = -1;
    float lastDetectedMidi = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleverVoicingEditor)
};
