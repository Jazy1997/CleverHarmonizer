#pragma once
#include <JuceHeader.h>

/**
 * LookAndFeel ispirato allo stile Serum / Vital:
 *   - Background quasi nero, pannelli leggermente più chiari
 *   - Accent arancio (#ff6a00)
 *   - Knob rotari con arco SVG-style e glow
 *   - Slider track sottile, thumb rettangolare
 *   - Bottoni flat con bordo luminoso quando attivi
 */
class SerumLAF : public juce::LookAndFeel_V4
{
public:
    // ── Palette ────────────────────────────────────────────────────────────
    static constexpr juce::uint32 C_BG         = 0xff0d0d1c;
    static constexpr juce::uint32 C_PANEL      = 0xff13132a;
    static constexpr juce::uint32 C_PANEL2     = 0xff1a1a35;
    static constexpr juce::uint32 C_BORDER     = 0xff2a2a50;
    static constexpr juce::uint32 C_ACCENT     = 0xffff6a00;   // orange
    static constexpr juce::uint32 C_ACCENT_DIM = 0xff994000;
    static constexpr juce::uint32 C_TEXT       = 0xffe0deff;
    static constexpr juce::uint32 C_TEXT_DIM   = 0xff7070a0;
    static constexpr juce::uint32 C_TRACK      = 0xff252545;

    SerumLAF()
    {
        // Global colour overrides
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(C_BG));
        setColour(juce::ComboBox::backgroundColourId,        juce::Colour(C_PANEL2));
        setColour(juce::ComboBox::textColourId,              juce::Colour(C_TEXT));
        setColour(juce::ComboBox::outlineColourId,           juce::Colour(C_BORDER));
        setColour(juce::ComboBox::arrowColourId,             juce::Colour(C_ACCENT));
        setColour(juce::PopupMenu::backgroundColourId,       juce::Colour(C_PANEL));
        setColour(juce::PopupMenu::textColourId,             juce::Colour(C_TEXT));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(C_ACCENT_DIM));
        setColour(juce::PopupMenu::highlightedTextColourId,  juce::Colour(C_TEXT));
        setColour(juce::AlertWindow::backgroundColourId,     juce::Colour(C_PANEL));
        setColour(juce::AlertWindow::textColourId,           juce::Colour(C_TEXT));
        setColour(juce::TextEditor::backgroundColourId,      juce::Colour(C_PANEL2));
        setColour(juce::TextEditor::textColourId,            juce::Colour(C_TEXT));
        setColour(juce::TextEditor::outlineColourId,         juce::Colour(C_BORDER));
        setColour(juce::TextEditor::focusedOutlineColourId,  juce::Colour(C_ACCENT));
        setColour(juce::ListBox::backgroundColourId,         juce::Colour(C_PANEL));
        setColour(juce::TableHeaderComponent::backgroundColourId, juce::Colour(C_PANEL2));
        setColour(juce::TableHeaderComponent::textColourId,       juce::Colour(C_ACCENT));
    }

    // ── Rotary Knob ───────────────────────────────────────────────────────
    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int w, int h,
                          float sliderPos,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& /*slider*/) override
    {
        const float cx   = x + w * 0.5f;
        const float cy   = y + h * 0.5f;
        const float r    = std::min(w, h) * 0.5f - 4.0f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Outer glow ring
        juce::Path glow;
        glow.addEllipse(cx - r - 3, cy - r - 3, (r + 3) * 2, (r + 3) * 2);
        g.setColour(juce::Colour(C_ACCENT).withAlpha(0.08f));
        g.fillPath(glow);

        // Track arc (background)
        juce::Path trackArc;
        trackArc.addArc(cx - r, cy - r, r * 2, r * 2,
                        rotaryStartAngle, rotaryEndAngle, true);
        juce::PathStrokeType stroke(2.5f, juce::PathStrokeType::curved,
                                    juce::PathStrokeType::rounded);
        g.setColour(juce::Colour(C_TRACK));
        g.strokePath(trackArc, stroke);

        // Value arc (filled up to current position)
        juce::Path valueArc;
        valueArc.addArc(cx - r, cy - r, r * 2, r * 2,
                        rotaryStartAngle, angle, true);
        g.setColour(juce::Colour(C_ACCENT));
        g.strokePath(valueArc, stroke);

        // Knob body
        g.setColour(juce::Colour(C_PANEL2));
        g.fillEllipse(cx - r + 5, cy - r + 5, (r - 5) * 2, (r - 5) * 2);
        g.setColour(juce::Colour(C_BORDER));
        g.drawEllipse(cx - r + 5, cy - r + 5, (r - 5) * 2, (r - 5) * 2, 1.0f);

        // Indicator line
        const float lineR  = r - 7.0f;
        const float lineR2 = r - 12.0f;
        g.setColour(juce::Colour(C_ACCENT));
        g.drawLine(cx + lineR2 * std::cos(angle - juce::MathConstants<float>::halfPi),
                   cy + lineR2 * std::sin(angle - juce::MathConstants<float>::halfPi),
                   cx + lineR  * std::cos(angle - juce::MathConstants<float>::halfPi),
                   cy + lineR  * std::sin(angle - juce::MathConstants<float>::halfPi),
                   2.0f);
    }

    // ── Linear Slider ─────────────────────────────────────────────────────
    void drawLinearSlider(juce::Graphics& g,
                          int x, int y, int w, int h,
                          float sliderPos,
                          float /*minSliderPos*/, float /*maxSliderPos*/,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        const bool isV = (style == juce::Slider::LinearVertical);

        if (isV)
        {
            const float cx   = x + w * 0.5f;
            // Track
            g.setColour(juce::Colour(C_TRACK));
            g.fillRoundedRectangle(cx - 2, static_cast<float>(y),
                                   4.0f, static_cast<float>(h), 2.0f);
            // Fill
            g.setColour(juce::Colour(C_ACCENT).withAlpha(0.35f));
            g.fillRoundedRectangle(cx - 2, sliderPos, 4.0f,
                                   y + h - sliderPos, 2.0f);
            // Thumb
            g.setColour(juce::Colour(C_ACCENT));
            g.fillRoundedRectangle(cx - 7, sliderPos - 4, 14, 8, 2.0f);
            g.setColour(juce::Colour(C_BORDER));
            g.drawRoundedRectangle(cx - 7, sliderPos - 4, 14, 8, 2.0f, 1.0f);
        }
        else
        {
            const float cy = y + h * 0.5f;
            // Track
            g.setColour(juce::Colour(C_TRACK));
            g.fillRoundedRectangle(static_cast<float>(x), cy - 2,
                                   static_cast<float>(w), 4.0f, 2.0f);
            // Fill
            g.setColour(juce::Colour(C_ACCENT).withAlpha(0.35f));
            g.fillRoundedRectangle(static_cast<float>(x), cy - 2,
                                   sliderPos - x, 4.0f, 2.0f);
            // Thumb
            g.setColour(juce::Colour(C_ACCENT));
            g.fillRoundedRectangle(sliderPos - 4, cy - 7, 8, 14, 2.0f);
            g.setColour(juce::Colour(C_BORDER));
            g.drawRoundedRectangle(sliderPos - 4, cy - 7, 8, 14, 2.0f, 1.0f);
        }

        juce::ignoreUnused(slider);
    }

    int getSliderThumbRadius(juce::Slider&) override { return 7; }

    // ── Buttons ───────────────────────────────────────────────────────────
    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& /*bg*/,
                              bool isHighlighted,
                              bool isDown) override
    {
        auto r   = button.getLocalBounds().toFloat().reduced(0.5f);
        bool on  = button.getToggleState();

        juce::Colour fill = on  ? juce::Colour(C_ACCENT).withAlpha(0.25f)
                                : juce::Colour(C_PANEL2);
        if (isDown)       fill = fill.brighter(0.15f);
        if (isHighlighted)fill = fill.brighter(0.08f);

        g.setColour(fill);
        g.fillRoundedRectangle(r, 3.0f);

        juce::Colour border = on ? juce::Colour(C_ACCENT)
                                 : juce::Colour(C_BORDER);
        g.setColour(border);
        g.drawRoundedRectangle(r, 3.0f, on ? 1.5f : 1.0f);
    }

    void drawButtonText(juce::Graphics& g,
                        juce::TextButton& button,
                        bool /*isHighlighted*/,
                        bool /*isDown*/) override
    {
        bool on = button.getToggleState();
        g.setColour(on ? juce::Colour(C_ACCENT) : juce::Colour(C_TEXT_DIM));
        g.setFont(juce::Font(juce::FontOptions().withHeight(11.0f)));
        g.drawText(button.getButtonText(), button.getLocalBounds(),
                   juce::Justification::centred);
    }

    // ── TextBox inside slider ─────────────────────────────────────────────
    juce::Label* createSliderTextBox(juce::Slider& slider) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox(slider);
        l->setColour(juce::Label::textColourId,           juce::Colour(C_TEXT));
        l->setColour(juce::Label::backgroundColourId,     juce::Colours::transparentBlack);
        l->setColour(juce::Label::outlineColourId,        juce::Colours::transparentBlack);
        l->setColour(juce::TextEditor::textColourId,      juce::Colour(C_TEXT));
        l->setColour(juce::TextEditor::backgroundColourId,juce::Colour(C_PANEL2));
        l->setFont(juce::Font(juce::FontOptions().withHeight(10.5f)));
        return l;
    }
};
