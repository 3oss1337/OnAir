#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"

namespace radiomic
{

class MeterBar final : public juce::Component
{
public:
    explicit MeterBar(juce::String label) : label_(std::move(label)) {}

    void setLevels(float peak, float rms) noexcept
    {
        peak_ = peak;
        rms_ = rms;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto labelArea = r.removeFromLeft(46.0f);
        g.setColour(theme::textMuted);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(label_, labelArea, juce::Justification::centredLeft);

        auto bar = r.reduced(0.0f, 7.0f);
        g.setColour(theme::panelAlt);
        g.fillRoundedRectangle(bar, 3.0f);
        g.setColour(theme::outline);
        g.drawRoundedRectangle(bar, 3.0f, 1.0f);

        const auto dbToNorm = [](float lin) {
            const float db = juce::Decibels::gainToDecibels(lin, -60.0f);
            return juce::jlimit(0.0f, 1.0f, juce::jmap(db, -60.0f, 0.0f, 0.0f, 1.0f));
        };

        const float rmsN = dbToNorm(rms_);
        const float peakN = dbToNorm(peak_);

        if (rmsN > 0.001f)
        {
            auto fill = bar.withWidth(bar.getWidth() * rmsN);
            juce::ColourGradient grad(theme::accent, bar.getX(), 0.0f, theme::danger, bar.getRight(), 0.0f, false);
            grad.addColour(0.6, theme::accent);
            grad.addColour(0.85, theme::warning);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(fill, 3.0f);
        }

        if (peakN > 0.001f)
        {
            const float x = bar.getX() + bar.getWidth() * peakN;
            g.setColour(theme::text);
            g.fillRect(x - 1.0f, bar.getY() - 1.0f, 2.0f, bar.getHeight() + 2.0f);
        }
    }

private:
    juce::String label_;
    float peak_ = 0.0f;
    float rms_ = 0.0f;
};

class StatusPill final : public juce::Component
{
public:
    void setStatus(const juce::String& text, juce::Colour colour)
    {
        text_ = text;
        colour_ = colour;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(colour_.withAlpha(0.16f));
        g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
        g.setColour(colour_);
        g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.2f);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(text_, r, juce::Justification::centred);
    }

private:
    juce::String text_ = "MONITORING OFF";
    juce::Colour colour_ = theme::warning;
};

} 
