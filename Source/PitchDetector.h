#pragma once
#include <vector>
#include <atomic>

/**
 * Monophonic pitch detector using the YIN algorithm
 * (de Cheveigné & Kawahara, 2002).
 *
 * Mirrors the behaviour of [p AdjustableTracking] in the Max patch,
 * which uses sigmund~ with configurable npts/hop/minpower.
 *
 * Usage:
 *   - Call prepare() once at plugin initialisation.
 *   - Call setStability() to select the quality/latency trade-off.
 *   - Call processSamples() every audio block.
 *   - Poll getLastMidi() / isVoiced() from the audio thread.
 */
class PitchDetector
{
public:
    /** Stability levels, matching the Max patch dial. */
    enum class Stability { Hyper = 0, Fast, Balanced, Moderate, Stable };

    void prepare(double sampleRate);
    void setStability(Stability level);
    void reset();

    /**
     * Feed new audio samples.  When the internal accumulation buffer is full,
     * a YIN analysis is run and lastMidi / voiced are updated.
     */
    void processSamples(const float* samples, int numSamples);

    /** Latest MIDI pitch estimate (fractional), or -1 if unvoiced/below gate. */
    float getLastMidi()  const noexcept { return lastMidi.load(); }
    bool  isVoiced()     const noexcept { return lastMidi.load() > 0.0f; }

    /** Current analysis buffer size (samples). */
    int   getBufferSize() const noexcept { return bufferSize; }

private:
    float runYIN(const float* buffer, int halfLen);
    static float wrapPhase(float p) noexcept;

    // Per-stability parameters
    struct StabilityParams { int bufSize; float threshold; float ampGate; };
    static const StabilityParams PARAMS[5];

    double sampleRate    = 44100.0;
    int    bufferSize    = 2048;   // total samples needed (2 × YIN half-window)
    float  threshold     = 0.10f;
    float  ampGate       = 0.005f; // RMS below which we consider silence

    std::vector<float> accumBuffer;
    int                accumPos = 0;

    std::atomic<float> lastMidi { -1.0f };
};
