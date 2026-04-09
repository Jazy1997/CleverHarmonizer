#include "PluginProcessor.h"
#include "PluginEditor.h"

// ─────────────────────────── parameter layout ────────────────────────────────

juce::AudioProcessorValueTreeState::ParameterLayout
CleverVoicingProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Root: 0=C … 11=B
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "root", "Root", 0, 11, 0));

    // Voicing type index (0-based, up to MAX_TYPES-1)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "voicingType", "Voicing Type", 0, VoicingMatrix::MAX_TYPES - 1, 0));

    // Stability: 0=Hyper … 4=Stable
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        "stability", "Stability", 0, 4, 2));

    // Glide time in ms
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "glideTime", "Glide Time",
        juce::NormalisableRange<float>(0.0f, 2000.0f, 1.0f, 0.3f), 0.0f));

    // Glide mode: true = smooth, false = stepped
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "glideMode", "Smooth Glide", true));

    // Harmony mix: how loud the harmonies are relative to the dry signal
    // 0.0 = harmonies off, 1.0 = harmonies at full level
    // The dry signal ALWAYS passes through at unity gain.
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "harmonyMix", "Harmony Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f), 0.8f));

    // Master output gain in dB
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "gain", "Output Gain",
        juce::NormalisableRange<float>(-24.0f, 6.0f), 0.0f));

    // Per-voice volume (0..1) and pan (-1..+1)
    static const char* vnames[] = {"V1","V2","V3","V4"};
    static const char* ids[]    = {"0","1","2","3"};
    for (int v = 0; v < 4; ++v)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::String("voice") + ids[v] + "Vol",
            juce::String(vnames[v]) + " Volume",
            juce::NormalisableRange<float>(0.0f, 1.0f), 1.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::String("voice") + ids[v] + "Pan",
            juce::String(vnames[v]) + " Pan",
            juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f));
    }

    return { params.begin(), params.end() };
}

// ─────────────────────────── constructor ─────────────────────────────────────

CleverVoicingProcessor::CleverVoicingProcessor()
    : AudioProcessor(BusesProperties()
          .withInput ("Input",  juce::AudioChannelSet::mono(),   true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , valueTreeState(*this, nullptr, "CleverVoicingState", createParameterLayout())
{
    pRoot        = valueTreeState.getRawParameterValue("root");
    pVoicingType = valueTreeState.getRawParameterValue("voicingType");
    pStability   = valueTreeState.getRawParameterValue("stability");
    pGlideTime   = valueTreeState.getRawParameterValue("glideTime");
    pGlideMode   = valueTreeState.getRawParameterValue("glideMode");
    pHarmonyMix  = valueTreeState.getRawParameterValue("harmonyMix");
    pGain        = valueTreeState.getRawParameterValue("gain");

    for (int v = 0; v < 4; ++v)
    {
        pVoiceVol[v] = valueTreeState.getRawParameterValue("voice" + juce::String(v) + "Vol");
        pVoicePan[v] = valueTreeState.getRawParameterValue("voice" + juce::String(v) + "Pan");
    }
}

// ─────────────────────────── prepare / release ───────────────────────────────

void CleverVoicingProcessor::prepareToPlay(double sr, int samplesPerBlock)
{
    pitchDetector.prepare(sr);
    pitchDetector.setStability(stabilityFromIndex(static_cast<int>(pStability->load())));
    cachedStability = static_cast<int>(pStability->load());

    for (int v = 0; v < 4; ++v)
    {
        vocoders[v].prepare(sr);
        gliders[v].prepare(sr);
        gliders[v].reset(0.0f);
    }

    voiceTmp.setSize(1, samplesPerBlock);
    mixL.setSize(1, samplesPerBlock);
    mixR.setSize(1, samplesPerBlock);

    setLatencySamples(PhaseVocoder::getLatency());
}

void CleverVoicingProcessor::releaseResources()
{
    for (auto& v : vocoders) v.reset();
    for (auto& g : gliders)  g.reset(0.0f);
    pitchDetector.reset();
}

// ─────────────────────────── processBlock ────────────────────────────────────

void CleverVoicingProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numOut     = getTotalNumOutputChannels();

    // Mono input is always channel 0
    const float* monoIn = buffer.getReadPointer(0);

    // ── Resize work buffers if host changed block size ────────────────────
    if (voiceTmp.getNumSamples() != numSamples)
    {
        voiceTmp.setSize(1, numSamples, false, false, true);
        mixL.setSize(1, numSamples, false, false, true);
        mixR.setSize(1, numSamples, false, false, true);
    }

    // ── Update stability ──────────────────────────────────────────────────
    {
        const int cur = static_cast<int>(pStability->load());
        if (cur != cachedStability)
        {
            pitchDetector.setStability(stabilityFromIndex(cur));
            cachedStability = cur;
        }
    }

    // ── Update glide params ───────────────────────────────────────────────
    const float glideMs = pGlideTime->load();
    const bool  stepped = (pGlideMode->load() < 0.5f);
    for (int v = 0; v < 4; ++v)
    {
        gliders[v].setGlideTime(glideMs);
        gliders[v].setSteppedMode(stepped);
    }

    // ── Input peak for VU meter ───────────────────────────────────────────
    {
        float pk = 0.0f;
        for (int i = 0; i < numSamples; ++i)
            pk = std::max(pk, std::abs(monoIn[i]));
        inputPeak.store(pk, std::memory_order_relaxed);
    }

    // ── Pitch detection ───────────────────────────────────────────────────
    pitchDetector.processSamples(monoIn, numSamples);

    const float midi = pitchDetector.getLastMidi();
    if (midi > 0.0f && midi != lastMidiNote)
    {
        lastMidiNote = midi;
        const int root        = static_cast<int>(pRoot->load());
        const int voicingType = juce::jlimit(0, voicingMatrix.getNumTypes() - 1,
                                              static_cast<int>(pVoicingType->load()));
        const int pitchClass  = (static_cast<int>(midi) % 12 + 12) % 12;
        const int index       = (pitchClass - root + 12) % 12;
        const auto offsets    = voicingMatrix.lookup(voicingType, index);
        for (int v = 0; v < 4; ++v)
            currentOffsets[v] = static_cast<float>(offsets[static_cast<size_t>(v)]);
    }
    else if (midi <= 0.0f)
    {
        lastMidiNote = -1.0f;
    }

    // Recalculate if root/type changed while holding a note
    {
        const int curRoot = static_cast<int>(pRoot->load());
        const int curType = juce::jlimit(0, voicingMatrix.getNumTypes() - 1,
                                          static_cast<int>(pVoicingType->load()));
        if ((curRoot != cachedRoot || curType != cachedVoicingType) && lastMidiNote > 0.0f)
        {
            const int pitchClass = (static_cast<int>(lastMidiNote) % 12 + 12) % 12;
            const int index      = (pitchClass - curRoot + 12) % 12;
            const auto offsets   = voicingMatrix.lookup(curType, index);
            for (int v = 0; v < 4; ++v)
                currentOffsets[v] = static_cast<float>(offsets[static_cast<size_t>(v)]);
        }
        cachedRoot        = curRoot;
        cachedVoicingType = curType;
    }

    // ── Accumulate voices into stereo mix ─────────────────────────────────
    mixL.clear();
    mixR.clear();

    for (int v = 0; v < 4; ++v)
    {
        // Glide-smoothed offset
        const float targetOffset = (lastMidiNote > 0.0f) ? currentOffsets[v] : 0.0f;
        const float smoothOffset = gliders[v].process(targetOffset, numSamples);

        vocoders[v].setShiftSemitones(smoothOffset);
        vocoders[v].processBlock(monoIn, voiceTmp.getWritePointer(0), numSamples);

        // Per-voice peak for VU meter
        {
            float pk = 0.0f;
            const float* vp = voiceTmp.getReadPointer(0);
            for (int i = 0; i < numSamples; ++i) pk = std::max(pk, std::abs(vp[i]));
            voiceOutPeak[v].store(pk, std::memory_order_relaxed);
        }

        // Constant-power panning
        const float vol = pVoiceVol[v]->load();
        const float pan = pVoicePan[v]->load();   // -1=full left, +1=full right

        // Map pan to angle in [0, π/2]
        const float angle  = (pan + 1.0f) * 0.5f * juce::MathConstants<float>::halfPi;
        const float lGain  = vol * 0.25f * std::cos(angle);
        const float rGain  = vol * 0.25f * std::sin(angle);

        juce::FloatVectorOperations::addWithMultiply(
            mixL.getWritePointer(0), voiceTmp.getReadPointer(0), lGain, numSamples);
        juce::FloatVectorOperations::addWithMultiply(
            mixR.getWritePointer(0), voiceTmp.getReadPointer(0), rGain, numSamples);
    }

    // ── Final mix: output = gainLin * (dryIn + harmonyMix * voices) ─────
    // monoIn still points to buffer ch0 which has NOT been modified yet.
    // We need to write output channels, but ch0 IS the dry source, so we
    // must copy it before overwriting.

    const float harmonyMix = pHarmonyMix->load();
    const float gainLin    = juce::Decibels::decibelsToGain(pGain->load());

    // Save a copy of the dry mono input
    voiceTmp.copyFrom(0, 0, monoIn, numSamples);
    const float* dryIn = voiceTmp.getReadPointer(0);

    // L channel: gainLin * (dryIn + harmonyMix * mixL)
    if (numOut >= 1)
    {
        float* outL = buffer.getWritePointer(0);
        juce::FloatVectorOperations::copy(outL, dryIn, numSamples);
        juce::FloatVectorOperations::addWithMultiply(
            outL, mixL.getReadPointer(0), harmonyMix, numSamples);
        juce::FloatVectorOperations::multiply(outL, gainLin, numSamples);
    }

    // R channel: gainLin * (dryIn + harmonyMix * mixR)
    if (numOut >= 2)
    {
        float* outR = buffer.getWritePointer(1);
        juce::FloatVectorOperations::copy(outR, dryIn, numSamples);
        juce::FloatVectorOperations::addWithMultiply(
            outR, mixR.getReadPointer(0), harmonyMix, numSamples);
        juce::FloatVectorOperations::multiply(outR, gainLin, numSamples);
    }
}

// ─────────────────────────── state save / restore ────────────────────────────

void CleverVoicingProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = valueTreeState.copyState();
    voicingMatrix.saveToValueTree(state);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void CleverVoicingProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && xml->hasTagName(valueTreeState.state.getType()))
    {
        auto newState = juce::ValueTree::fromXml(*xml);
        voicingMatrix.loadFromValueTree(newState);
        valueTreeState.replaceState(newState);
    }
}

// ─────────────────────────── helpers ─────────────────────────────────────────

void CleverVoicingProcessor::voicingMatrixChanged()
{
    lastMidiNote = -999.0f; // force recalculation
}

bool CleverVoicingProcessor::importVoicingCSV(const juce::String& csv)
{
    bool ok = voicingMatrix.importFromCSV(csv);
    if (ok) voicingMatrixChanged();
    return ok;
}

juce::String CleverVoicingProcessor::exportVoicingCSV() const
{
    return voicingMatrix.exportToCSV();
}

PitchDetector::Stability CleverVoicingProcessor::stabilityFromIndex(int idx)
{
    switch (idx)
    {
        case 0:  return PitchDetector::Stability::Hyper;
        case 1:  return PitchDetector::Stability::Fast;
        default:
        case 2:  return PitchDetector::Stability::Balanced;
        case 3:  return PitchDetector::Stability::Moderate;
        case 4:  return PitchDetector::Stability::Stable;
    }
}

// ─────────────────────────── editor + entry ──────────────────────────────────

juce::AudioProcessorEditor* CleverVoicingProcessor::createEditor()
{
    return new CleverVoicingEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CleverVoicingProcessor();
}
