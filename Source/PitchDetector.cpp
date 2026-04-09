#include "PitchDetector.h"
#include <cmath>
#include <algorithm>
#include <numeric>

// ─────────────────────────── stability table ─────────────────────────────────
// bufSize: total samples buffered before analysis.
//   YIN uses half this as the integration window (τ_max = bufSize/2).
// threshold: lower = more confident pitch required (fewer false detections).
// ampGate:   minimum RMS to consider the signal voiced.

const PitchDetector::StabilityParams PitchDetector::PARAMS[5] =
{
    //  bufSize   thresh   ampGate
    //  thresh: YIN CMND threshold (lower = stricter). Real sung voice typically
    //  has CMND ~0.10-0.20 at the fundamental, so we need lenient values here.
    {     512,   0.25f,   0.002f  },   // Hyper
    {    1024,   0.22f,   0.002f  },   // Fast
    {    2048,   0.18f,   0.002f  },   // Balanced  ← default
    {    4096,   0.15f,   0.003f  },   // Moderate
    {    8192,   0.12f,   0.004f  },   // Stable
};

// ─────────────────────────── public API ──────────────────────────────────────

void PitchDetector::prepare(double sr)
{
    sampleRate = sr;
    setStability(Stability::Balanced);
    reset();
}

void PitchDetector::setStability(Stability level)
{
    const auto& p = PARAMS[static_cast<int>(level)];
    bufferSize    = p.bufSize;
    threshold     = p.threshold;
    ampGate       = p.ampGate;

    // bufferSize must be even (YIN uses bufSize/2 as window)
    if (bufferSize % 2 != 0) bufferSize++;

    accumBuffer.assign(static_cast<size_t>(bufferSize), 0.0f);
    accumPos = 0;
    lastMidi.store(-1.0f);
}

void PitchDetector::reset()
{
    if (!accumBuffer.empty())
        std::fill(accumBuffer.begin(), accumBuffer.end(), 0.0f);
    accumPos = 0;
    lastMidi.store(-1.0f);
}

// ─────────────────────────── feed samples ────────────────────────────────────

void PitchDetector::processSamples(const float* samples, int numSamples)
{
    const int hopSize = bufferSize / 4; // 75 % overlap → new pitch every bufSize/4 samples

    for (int i = 0; i < numSamples; ++i)
    {
        accumBuffer[static_cast<size_t>(accumPos)] = samples[i];
        ++accumPos;

        if (accumPos < bufferSize) continue;

        // ── Buffer is full: run amplitude gate then YIN ─────────────────
        float sumSq = 0.0f;
        for (int j = 0; j < bufferSize; ++j)
            sumSq += accumBuffer[static_cast<size_t>(j)] * accumBuffer[static_cast<size_t>(j)];
        float rms = std::sqrt(sumSq / static_cast<float>(bufferSize));

        if (rms >= ampGate)
        {
            float midi = runYIN(accumBuffer.data(), bufferSize / 2);
            // Snap to nearest semitone (mirrors `+ 0.5 → round` in Max)
            if (midi > 0.0f)
                midi = std::round(midi);
            lastMidi.store(midi);
        }
        else
        {
            lastMidi.store(-1.0f);
        }

        // Overlap: shift buffer by hopSize (keep recent history)
        std::copy(accumBuffer.begin() + hopSize,
                  accumBuffer.end(),
                  accumBuffer.begin());
        accumPos = bufferSize - hopSize;
    }
}

// ─────────────────────────── YIN algorithm ───────────────────────────────────
//
// Runs on `buffer[0 .. bufSize*2 - 1]` where halfLen = bufSize.
// Step 1: difference function   d(τ) = Σ(x[j] - x[j+τ])²   j=0..halfLen-1
// Step 2: cumulative mean normalised difference (CMND)
// Step 3: find first τ with CMND < threshold  (local minimum search)
// Step 4: parabolic interpolation for sub-sample accuracy
// Step 5: frequency → MIDI conversion

float PitchDetector::runYIN(const float* buffer, int halfLen)
{
    if (halfLen < 8) return -1.0f;

    std::vector<float> d(static_cast<size_t>(halfLen), 0.0f);

    // ── Step 1: difference function ─────────────────────────────────────
    for (int tau = 1; tau < halfLen; ++tau)
    {
        float sum = 0.0f;
        for (int j = 0; j < halfLen; ++j)
        {
            float diff = buffer[j] - buffer[j + tau];
            sum += diff * diff;
        }
        d[static_cast<size_t>(tau)] = sum;
    }

    // ── Step 2: CMND ────────────────────────────────────────────────────
    std::vector<float> cmnd(static_cast<size_t>(halfLen), 1.0f);
    float runningSum = 0.0f;
    for (int tau = 1; tau < halfLen; ++tau)
    {
        runningSum += d[static_cast<size_t>(tau)];
        if (runningSum > 0.0f)
            cmnd[static_cast<size_t>(tau)] = d[static_cast<size_t>(tau)] * static_cast<float>(tau) / runningSum;
        else
            cmnd[static_cast<size_t>(tau)] = 1.0f;
    }

    // ── Step 3: threshold search ─────────────────────────────────────────
    // Skip first few lags that correspond to frequencies above 2000 Hz
    int minTau = static_cast<int>(std::ceil(static_cast<float>(sampleRate) / 2000.0f));
    int maxTau = std::min(halfLen - 2,
                          static_cast<int>(std::ceil(static_cast<float>(sampleRate) / 50.0f)));

    int bestTau = -1;
    for (int tau = minTau; tau <= maxTau; ++tau)
    {
        if (cmnd[static_cast<size_t>(tau)] < threshold)
        {
            // Walk to the local minimum
            while (tau + 1 <= maxTau &&
                   cmnd[static_cast<size_t>(tau + 1)] < cmnd[static_cast<size_t>(tau)])
                ++tau;
            bestTau = tau;
            break;
        }
    }

    if (bestTau < 1)
    {
        // Fallback (YIN paper §4): if nothing passes the threshold, use the
        // tau with the absolute minimum CMND in the valid range.
        // Only accept it if it's reasonably confident (< 0.45 = ~"probably voiced").
        int minIdx = minTau;
        for (int tau = minTau + 1; tau <= maxTau; ++tau)
            if (cmnd[static_cast<size_t>(tau)] < cmnd[static_cast<size_t>(minIdx)])
                minIdx = tau;

        if (cmnd[static_cast<size_t>(minIdx)] < 0.45f)
            bestTau = minIdx;
        else
            return -1.0f;
    }

    // ── Step 4: parabolic interpolation ──────────────────────────────────
    float refinedTau;
    if (bestTau > 0 && bestTau < halfLen - 1)
    {
        float s0 = cmnd[static_cast<size_t>(bestTau - 1)];
        float s1 = cmnd[static_cast<size_t>(bestTau)];
        float s2 = cmnd[static_cast<size_t>(bestTau + 1)];
        float denom = 2.0f * (2.0f * s1 - s2 - s0);
        if (std::abs(denom) > 1e-9f)
            refinedTau = static_cast<float>(bestTau) + (s2 - s0) / denom;
        else
            refinedTau = static_cast<float>(bestTau);
    }
    else
    {
        refinedTau = static_cast<float>(bestTau);
    }

    if (refinedTau <= 0.0f) return -1.0f;

    // ── Step 5: frequency → MIDI ─────────────────────────────────────────
    float freq = static_cast<float>(sampleRate) / refinedTau;
    if (freq < 40.0f || freq > 2200.0f) return -1.0f;

    float midi = 12.0f * std::log2(freq / 440.0f) + 69.0f;
    return midi;
}
