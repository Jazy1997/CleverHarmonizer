#pragma once

/**
 * Per-voice portamento/glide processor.
 * Mirrors the behaviour of Max's [line] object used in the BbMidiQuantGlide subpatch:
 * smoothly interpolates a semitone-offset value from its current position
 * to a new target over `glideTimeMs` milliseconds.
 *
 * Call process() once per audio block; it advances the interpolation by
 * `numSamples` samples and returns the current interpolated value.
 */
class GlideProcessor
{
public:
    void   prepare(double sampleRate);

    /** Glide time in milliseconds (0 = instant jump). */
    void   setGlideTime(float milliseconds) noexcept { glideTimeMs = milliseconds; }

    /** In stepped mode the value snaps instantly, same as `round` mode in Max. */
    void   setSteppedMode(bool stepped)     noexcept { steppedMode = stepped; }

    /** Hard-reset to a value (used when plugin is initialised or reset). */
    void   reset(float value)               noexcept;

    /**
     * Advance interpolation by numSamples toward newTarget.
     * Returns the interpolated value at the end of the block.
     */
    float  process(float newTarget, int numSamples) noexcept;

    float  getCurrentValue() const noexcept { return currentValue; }

private:
    float  currentValue  = 0.0f;
    float  targetValue   = 0.0f;
    float  sampleRate    = 44100.0f;
    float  glideTimeMs   = 0.0f;
    bool   steppedMode   = false;
};
