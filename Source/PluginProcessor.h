#pragma once
#include <JuceHeader.h>
#include "PitchDetector.h"
#include "PhaseVocoder.h"
#include "VoicingMatrix.h"
#include "GlideProcessor.h"

/**
 * Main AudioProcessor — mono in, stereo out.
 *
 * Signal flow:
 *   Audio in ──► PitchDetector ──► midi_pitch
 *                                      │
 *   Root param ─────────────────────────┤
 *              index = (pitch%12 - root + 12) % 12
 *                                      │
 *   VoicingType param ──► VoicingMatrix.lookup(type,index) ──► offsets[4]
 *                                      │
 *               GlideProcessor[0..3] ──► smooth_offset[4]
 *                                      │
 *               PhaseVocoder[0..3].setShift(smooth_offset)
 *               PhaseVocoder[0..3].processBlock() ──► voice[i]
 *                                      │
 *   Per-voice vol[i] / pan[i] ─────────┤
 *                                      │
 *   output_L = input + harmonyMix * Σ(voice[i] * leftGain[i])
 *   output_R = input + harmonyMix * Σ(voice[i] * rightGain[i])
 */
class CleverVoicingProcessor : public juce::AudioProcessor
{
public:
    CleverVoicingProcessor();
    ~CleverVoicingProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CleverVoicing"; }

    bool   acceptsMidi()          const override { return false; }
    bool   producesMidi()         const override { return false; }
    bool   isMidiEffect()         const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int    getNumPrograms()        override { return 1; }
    int    getCurrentProgram()     override { return 0; }
    void   setCurrentProgram(int)  override {}
    const juce::String getProgramName(int) override { return {}; }
    void   changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ── Public accessors (used by the Editor) ────────────────────────────
    juce::AudioProcessorValueTreeState& apvts() { return valueTreeState; }
    VoicingMatrix& getVoicingMatrix()            { return voicingMatrix; }

    // Debug / UI: expose pitch detection results and input level
    float getLastDetectedMidi()   const noexcept { return lastMidiNote; }
    float getCurrentOffset(int v) const noexcept { return (v >= 0 && v < 4) ? currentOffsets[v] : 0.0f; }
    float getInputPeak()          const noexcept { return inputPeak.load(std::memory_order_relaxed); }
    float getVoiceOutPeak(int v)  const noexcept { return (v>=0&&v<4) ? voiceOutPeak[v].load(std::memory_order_relaxed) : 0.0f; }

    void         voicingMatrixChanged();
    bool         importVoicingCSV(const juce::String& csv);
    juce::String exportVoicingCSV() const;

    static PitchDetector::Stability stabilityFromIndex(int idx);

private:
    juce::AudioProcessorValueTreeState valueTreeState;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // DSP modules
    PitchDetector pitchDetector;
    PhaseVocoder  vocoders[4];
    GlideProcessor gliders[4];
    VoicingMatrix voicingMatrix;

    // State
    float currentOffsets[4] = {};
    float lastMidiNote = -1.0f;

    // Cached param values for change detection
    int   cachedStability   = -1;
    int   cachedRoot        = -1;
    int   cachedVoicingType = -1;

    // Level meters (written in audio thread, read in UI thread)
    mutable std::atomic<float> inputPeak      { 0.0f };
    mutable std::atomic<float> voiceOutPeak[4]{ 0.0f, 0.0f, 0.0f, 0.0f };

    // Fast parameter pointers
    std::atomic<float>* pRoot        = nullptr;
    std::atomic<float>* pVoicingType = nullptr;
    std::atomic<float>* pStability   = nullptr;
    std::atomic<float>* pGlideTime   = nullptr;
    std::atomic<float>* pGlideMode   = nullptr;
    std::atomic<float>* pHarmonyMix  = nullptr;
    std::atomic<float>* pGain        = nullptr;
    std::atomic<float>* pVoiceVol[4] = {};
    std::atomic<float>* pVoicePan[4] = {};

    // Per-block work buffers (pre-allocated, no heap alloc in audio thread)
    juce::AudioBuffer<float> voiceTmp;   // single voice output
    juce::AudioBuffer<float> mixL;       // accumulated left  channel
    juce::AudioBuffer<float> mixR;       // accumulated right channel

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleverVoicingProcessor)
};
