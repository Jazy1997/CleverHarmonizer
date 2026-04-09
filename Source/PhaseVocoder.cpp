#include "PhaseVocoder.h"
#include <cmath>
#include <algorithm>

static constexpr float TWO_PI = 6.283185307179586f;

PhaseVocoder::PhaseVocoder()
    : inputFifo    (FFT_SIZE,     0.0f)
    , outputAccum  (FFT_SIZE * 2, 0.0f)
    , fftBuffer    (FFT_SIZE * 2, 0.0f)
    , fftOutBuffer (FFT_SIZE * 2, 0.0f)
    , analysisPhase (NUM_BINS, 0.0f)
    , synthesisPhase(NUM_BINS, 0.0f)
    , synthMag      (NUM_BINS, 0.0f)
    , synthPhaseInc (NUM_BINS, 0.0f)
    , dominantMag   (NUM_BINS, 0.0f)
    , window        (FFT_SIZE, 0.0f)
{
    // Build Hann window
    double windowSum = 0.0;
    for (int n = 0; n < FFT_SIZE; ++n)
    {
        window[static_cast<size_t>(n)] =
            0.5f * (1.0f - std::cos(TWO_PI * static_cast<float>(n)
                                    / static_cast<float>(FFT_SIZE - 1)));
        windowSum += window[static_cast<size_t>(n)];
    }
    // OLA normalisation factor (accounts for window gain + 4× overlap)
    windowScaleFactor = static_cast<float>(2.0 * HOP_SIZE / windowSum);
}

void PhaseVocoder::prepare(double sr)
{
    sampleRate = static_cast<float>(sr);
    reset();
}

void PhaseVocoder::reset()
{
    std::fill(inputFifo.begin(),     inputFifo.end(),     0.0f);
    std::fill(outputAccum.begin(),   outputAccum.end(),   0.0f);
    std::fill(fftBuffer.begin(),     fftBuffer.end(),     0.0f);
    std::fill(fftOutBuffer.begin(),  fftOutBuffer.end(),  0.0f);
    std::fill(analysisPhase.begin(), analysisPhase.end(), 0.0f);
    std::fill(synthesisPhase.begin(),synthesisPhase.end(),0.0f);
    std::fill(synthMag.begin(),      synthMag.end(),      0.0f);
    std::fill(synthPhaseInc.begin(), synthPhaseInc.end(), 0.0f);
    std::fill(dominantMag.begin(),   dominantMag.end(),   0.0f);

    fifoWritePos        = 0;
    samplesSinceLastHop = 0;
    outputWritePos      = 0;
    outputReadPos       = 0;
    // Read and write both start at 0.
    // The first ~FFT_SIZE output samples are zeros (the declared latency).
    // After 4 hops have fired, OLA reconstruction is complete and the
    // pitch-shifted output starts flowing. The host compensates for the
    // declared FFT_SIZE latency.
}

void PhaseVocoder::setShiftSemitones(float semitones) noexcept
{
    pitchRatio = std::pow(2.0f, semitones / 12.0f);
}

float PhaseVocoder::wrapPhase(float p) noexcept
{
    // Wrap to (-π, π]
    p = std::fmod(p + juce::MathConstants<float>::pi, TWO_PI);
    if (p < 0.0f) p += TWO_PI;
    return p - juce::MathConstants<float>::pi;
}

void PhaseVocoder::processHop()
{
    const float hopAngle = TWO_PI * static_cast<float>(HOP_SIZE)
                                  / static_cast<float>(FFT_SIZE);

    // ── 1. Window input and forward FFT ──────────────────────────────────
    for (int n = 0; n < FFT_SIZE; ++n)
    {
        int idx = (fifoWritePos + n) % FFT_SIZE;
        fftBuffer[static_cast<size_t>(2 * n)]     = inputFifo[static_cast<size_t>(idx)] * window[static_cast<size_t>(n)];
        fftBuffer[static_cast<size_t>(2 * n + 1)] = 0.0f;
    }
    fft.perform(reinterpret_cast<const std::complex<float>*>(fftBuffer.data()),
                reinterpret_cast<std::complex<float>*>(fftOutBuffer.data()), false);

    // ── 2. Analysis: instantaneous frequency, spectral remapping ─────────
    // Zero per-hop accumulators (class members → no heap alloc)
    for (int k = 0; k < NUM_BINS; ++k)
    {
        synthMag    [static_cast<size_t>(k)] = 0.0f;
        dominantMag [static_cast<size_t>(k)] = 0.0f;
        // Nominal phase increment as fallback (used when bin has no energy)
        synthPhaseInc[static_cast<size_t>(k)] = static_cast<float>(k) * pitchRatio * hopAngle;
    }

    for (int k = 0; k < NUM_BINS; ++k)
    {
        const float re  = fftOutBuffer[static_cast<size_t>(2 * k)];
        const float im  = fftOutBuffer[static_cast<size_t>(2 * k + 1)];
        const float mag = std::sqrt(re * re + im * im);
        const float phi = std::atan2(im, re);

        // Instantaneous frequency deviation
        const float expected = static_cast<float>(k) * hopAngle;
        const float dphi     = wrapPhase(phi - analysisPhase[static_cast<size_t>(k)] - expected);
        analysisPhase[static_cast<size_t>(k)] = phi;

        const float trueFreqBin = static_cast<float>(k) + dphi / hopAngle;

        // Map to output bin
        const int outK = juce::roundToInt(trueFreqBin * pitchRatio);
        if (outK < 0 || outK >= NUM_BINS) continue;

        const auto outIdx = static_cast<size_t>(outK);

        synthMag[outIdx] += mag;

        // Use dominant-source true frequency for synthesis phase increment
        if (mag > dominantMag[outIdx])
        {
            dominantMag  [outIdx] = mag;
            synthPhaseInc[outIdx] = trueFreqBin * pitchRatio * hopAngle;
        }
    }

    // ── 3. Synthesis: advance phases, build output spectrum ───────────────
    for (int k = 0; k < NUM_BINS; ++k)
    {
        const auto kIdx = static_cast<size_t>(k);
        synthesisPhase[kIdx] += synthPhaseInc[kIdx];
        fftBuffer[static_cast<size_t>(2 * k)]     = synthMag[kIdx] * std::cos(synthesisPhase[kIdx]);
        fftBuffer[static_cast<size_t>(2 * k + 1)] = synthMag[kIdx] * std::sin(synthesisPhase[kIdx]);
    }

    // ── 4. Conjugate-symmetric fill for real IFFT ─────────────────────────
    for (int k = NUM_BINS; k < FFT_SIZE; ++k)
    {
        const int mirror = FFT_SIZE - k;
        fftBuffer[static_cast<size_t>(2 * k)]     =  fftBuffer[static_cast<size_t>(2 * mirror)];
        fftBuffer[static_cast<size_t>(2 * k + 1)] = -fftBuffer[static_cast<size_t>(2 * mirror + 1)];
    }

    // ── 5. Inverse FFT ────────────────────────────────────────────────────
    fft.perform(reinterpret_cast<const std::complex<float>*>(fftBuffer.data()),
                reinterpret_cast<std::complex<float>*>(fftOutBuffer.data()), true);

    // ── 6. Overlap-add ────────────────────────────────────────────────────
    // juce::dsp::FFT already normalises the inverse by 1/N, so we must NOT
    // divide by FFT_SIZE here — doing so would make the output -66 dB (silent).
    const float scale = windowScaleFactor;
    for (int n = 0; n < FFT_SIZE; ++n)
    {
        const float s = fftOutBuffer[static_cast<size_t>(2 * n)] * window[static_cast<size_t>(n)] * scale;
        outputAccum[static_cast<size_t>((outputWritePos + n) % (FFT_SIZE * 2))] += s;
    }
    outputWritePos = (outputWritePos + HOP_SIZE) % (FFT_SIZE * 2);
}

void PhaseVocoder::processBlock(const float* input, float* output, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        inputFifo[static_cast<size_t>(fifoWritePos)] = input[i];
        fifoWritePos = (fifoWritePos + 1) % FFT_SIZE;
        ++samplesSinceLastHop;

        if (samplesSinceLastHop >= HOP_SIZE)
        {
            processHop();
            samplesSinceLastHop = 0;
        }

        output[i] = outputAccum[static_cast<size_t>(outputReadPos)];
        outputAccum[static_cast<size_t>(outputReadPos)] = 0.0f;
        outputReadPos = (outputReadPos + 1) % (FFT_SIZE * 2);
    }
}
