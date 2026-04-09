#pragma once
#include <JuceHeader.h>
#include <vector>
#include <complex>

/**
 * STFT-based pitch shifter (one instance per harmonic voice).
 * FFT_SIZE=2048, HOP_SIZE=512 (4× overlap), Hann window.
 *
 * Key fix vs. previous version:
 *   outputReadPos is initialised to FFT_SIZE (not 0) so that the read pointer
 *   starts exactly one full window behind the write pointer — this creates the
 *   declared FFT_SIZE latency and prevents the reader from consuming zeros
 *   that haven't been filled yet.
 */
class PhaseVocoder
{
public:
    static constexpr int FFT_ORDER = 11;
    static constexpr int FFT_SIZE  = 1 << FFT_ORDER;   // 2048
    static constexpr int HOP_SIZE  = FFT_SIZE / 4;     // 512, 4× overlap
    static constexpr int NUM_BINS  = FFT_SIZE / 2 + 1; // 1025

    PhaseVocoder();

    void prepare(double sampleRate);
    void reset();

    /** Pitch shift in semitones (negative = lower, positive = higher). */
    void setShiftSemitones(float semitones) noexcept;

    void processBlock(const float* input, float* output, int numSamples);

    static constexpr int getLatency() noexcept { return FFT_SIZE; }

private:
    void  processHop();
    static float wrapPhase(float p) noexcept;

    juce::dsp::FFT fft { FFT_ORDER };

    // Input FIFO
    std::vector<float> inputFifo;
    int fifoWritePos        = 0;
    int samplesSinceLastHop = 0;

    // Output overlap-add buffer (size = FFT_SIZE * 2)
    std::vector<float> outputAccum;
    int outputReadPos  = 0;
    int outputWritePos = 0;

    // FFT work buffers (interleaved re/im, size = FFT_SIZE * 2)
    std::vector<float> fftBuffer;
    std::vector<float> fftOutBuffer;

    // Phase tracking (per bin)
    std::vector<float> analysisPhase;
    std::vector<float> synthesisPhase;

    // Per-hop accumulators (class members to avoid heap alloc in audio thread)
    std::vector<float> synthMag;        // accumulated magnitude per output bin
    std::vector<float> synthPhaseInc;   // phase increment per output bin
    std::vector<float> dominantMag;     // track dominant-source magnitude per output bin

    // Hann window
    std::vector<float> window;
    float windowScaleFactor = 1.0f;

    float pitchRatio = 1.0f;
    float sampleRate = 44100.0f;
};
