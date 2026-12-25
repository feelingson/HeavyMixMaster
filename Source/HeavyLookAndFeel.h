#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

class HeavyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HeavyLookAndFeel()
    {
        setColour(juce::ComboBox::backgroundColourId,   juce::Colour(0xff22252b));
        setColour(juce::ComboBox::outlineColourId,      juce::Colour(0xff3b404c));
        setColour(juce::ComboBox::textColourId,         juce::Colours::white);
        setColour(juce::ComboBox::arrowColourId,        juce::Colour(0xffe04f33));

        setColour(juce::PopupMenu::backgroundColourId,            juce::Colour(0xff1e2127));
        setColour(juce::PopupMenu::textColourId,                  juce::Colours::white);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffe04f33));
        setColour(juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);

        setColour(juce::Slider::textBoxTextColourId,       juce::Colour(0xffd6dae0));
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff1e2127));
        setColour(juce::Slider::textBoxOutlineColourId,    juce::Colour(0xff323640));

        setColour(juce::TextButton::buttonColourId,   juce::Colour(0xff252932));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffe04f33));
        setColour(juce::TextButton::textColourOffId,  juce::Colours::white);
        setColour(juce::TextButton::textColourOnId,   juce::Colours::white);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float, float,
                          const juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const float trackH = 5.0f;
        const float cy     = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float trackY = cy - trackH * 0.5f;
        const float trackW = static_cast<float>(width);

        g.setColour(juce::Colour(0xff2b2f38));
        g.fillRoundedRectangle(static_cast<float>(x), trackY, trackW, trackH, 2.5f);

        const float fillW = std::clamp(sliderPos - static_cast<float>(x), 0.0f, trackW);
        const auto accent = slider.findColour(juce::Slider::thumbColourId);
        g.setColour(accent.withAlpha(0.85f));
        g.fillRoundedRectangle(static_cast<float>(x), trackY, fillW, trackH, 2.5f);

        const float thumbR = 6.0f;
        const float tx = std::clamp(sliderPos, static_cast<float>(x) + thumbR, static_cast<float>(x + width) - thumbR);
        g.setColour(juce::Colour(0xff121418));
        g.fillEllipse(tx - thumbR - 1.0f, cy - thumbR - 1.0f, (thumbR + 1.0f) * 2.0f, (thumbR + 1.0f) * 2.0f);
        g.setColour(accent);
        g.fillEllipse(tx - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted, bool) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool isOn   = button.getToggleState();
        const auto accent = button.findColour(juce::ToggleButton::tickColourId);

        g.setColour(isOn ? accent.withAlpha(0.22f)
                         : (shouldDrawButtonAsHighlighted ? juce::Colour(0xff2a2e38) : juce::Colour(0xff20232a)));
        g.fillRoundedRectangle(bounds, 5.0f);

        g.setColour(isOn ? accent : juce::Colour(0xff3b404c));
        g.drawRoundedRectangle(bounds, 5.0f, 1.15f);

        const float dotR = 3.2f;
        const float dotX = bounds.getX() + 8.5f;
        const float dotY = bounds.getCentreY();
        g.setColour(isOn ? accent : juce::Colour(0xff555b68));
        g.fillEllipse(dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);

        g.setColour(isOn ? juce::Colours::white : juce::Colour(0xffb5bcc7));
        g.setFont(juce::FontOptions(11.0f, isOn ? juce::Font::bold : juce::Font::plain));
        g.drawText(button.getButtonText(),
                   static_cast<int>(bounds.getX() + 16.0f),
                   static_cast<int>(bounds.getY()),
                   static_cast<int>(bounds.getWidth() - 18.0f),
                   static_cast<int>(bounds.getHeight()),
                   juce::Justification::centredLeft, true);
    }
};
