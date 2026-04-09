#pragma once
#include <JuceHeader.h>

/**
 * Vertical segmented VU meter (LED-style).
 * Call updatePeak() from the audio thread (atomic) and decay() from a UI timer.
 */
class VUMeterComponent : public juce::Component
{
public:
    void updatePeak(float newPeak) noexcept
    {
        float cur = peakAtomic.load(std::memory_order_relaxed);
        if (newPeak > cur)
            peakAtomic.store(newPeak, std::memory_order_relaxed);
    }

    // Call from UI timer (e.g. 20 Hz) to apply visual decay and repaint
    void tick()
    {
        float p = peakAtomic.load(std::memory_order_relaxed);
        displayPeak = std::max(p, displayPeak * 0.87f);
        peakAtomic.store(0.0f, std::memory_order_relaxed);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds();
        g.fillAll(juce::Colour(0xff181614));

        const float dB   = juce::Decibels::gainToDecibels(displayPeak, -60.0f);
        const float norm = juce::jlimit(0.0f, 1.0f,
                                        juce::jmap(dB, -60.0f, 6.0f, 0.0f, 1.0f));

        const int h       = b.getHeight();
        const int segH    = 3;
        const int gap     = 1;
        const int segStep = segH + gap;
        const int numSegs = h / segStep;
        const int active  = static_cast<int>(norm * numSegs);

        for (int s = 0; s < numSegs; ++s)
        {
            const int   y   = h - (s + 1) * segStep + b.getY();
            const float pos = static_cast<float>(s) / numSegs;

            juce::Colour col;
            if      (pos > 0.88f) col = juce::Colour(0xffcc3333);
            else if (pos > 0.72f) col = juce::Colour(0xffccbb22);
            else                  col = juce::Colour(0xff22bb44);

            g.setColour(s < active ? col : col.withAlpha(0.12f));
            g.fillRect(b.getX() + 2, y, b.getWidth() - 4, segH);
        }

        // dB scale labels on right edge
        g.setFont(juce::Font(juce::FontOptions().withHeight(7.5f)));
        g.setColour(juce::Colour(0xff888888));
        auto mark = [&](float dBv, const char* txt)
        {
            float yf = juce::jmap(dBv, -60.0f, 6.0f,
                                  static_cast<float>(h + b.getY()),
                                  static_cast<float>(b.getY()));
            g.drawText(txt, b.getX(), static_cast<int>(yf) - 4,
                       b.getWidth(), 9, juce::Justification::centred);
        };
        mark( 0.0f,  "0");
        mark(-6.0f,  "-6");
        mark(-12.0f, "-12");
        mark(-24.0f, "-24");
    }

private:
    std::atomic<float> peakAtomic { 0.0f };
    float              displayPeak = 0.0f;
};
