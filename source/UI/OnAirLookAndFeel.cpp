#include "OnAirLookAndFeel.h"

#include "Theme.h"

namespace radiomic
{

using namespace theme;

OnAirLookAndFeel::OnAirLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, background);
    setColour(juce::DocumentWindow::textColourId, text);

    setColour(juce::Label::textColourId, text);
    setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);

    setColour(juce::TextButton::buttonColourId, panelAlt);
    setColour(juce::TextButton::buttonOnColourId, accent);
    setColour(juce::TextButton::textColourOffId, text);
    setColour(juce::TextButton::textColourOnId, background);

    setColour(juce::ToggleButton::textColourId, text);
    setColour(juce::ToggleButton::tickColourId, accent);
    setColour(juce::ToggleButton::tickDisabledColourId, outline);

    setColour(juce::ComboBox::backgroundColourId, panelAlt);
    setColour(juce::ComboBox::textColourId, text);
    setColour(juce::ComboBox::outlineColourId, outline);
    setColour(juce::ComboBox::arrowColourId, textMuted);

    setColour(juce::PopupMenu::backgroundColourId, panel);
    setColour(juce::PopupMenu::textColourId, text);
    setColour(juce::PopupMenu::headerTextColourId, textMuted);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(0.22f));
    setColour(juce::PopupMenu::highlightedTextColourId, text);

    setColour(juce::Slider::textBoxTextColourId, text);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxHighlightColourId, accent.withAlpha(0.3f));
    setColour(juce::Slider::thumbColourId, accent);
    setColour(juce::Slider::trackColourId, accent);
    setColour(juce::Slider::backgroundColourId, outline);

    setColour(juce::TextEditor::backgroundColourId, panelAlt);
    setColour(juce::TextEditor::textColourId, text);
    setColour(juce::TextEditor::outlineColourId, outline);
    setColour(juce::TextEditor::focusedOutlineColourId, accent);

    setColour(juce::ListBox::backgroundColourId, panelAlt);
    setColour(juce::ListBox::textColourId, text);

    setColour(juce::ScrollBar::thumbColourId, outline.brighter(0.3f));
    setColour(juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
}

void OnAirLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                                            bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    juce::Colour base = backgroundColour;
    if (shouldDrawButtonAsDown)
        base = base.brighter(0.18f);
    else if (shouldDrawButtonAsHighlighted)
        base = base.brighter(0.09f);

    g.setColour(base);
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(base.brighter(0.12f));
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);
}

void OnAirLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setFont(getTextButtonFont(button, button.getHeight()));
    g.setColour(button.findColour(button.getToggleState() ? juce::TextButton::textColourOnId
                                                         : juce::TextButton::textColourOffId));
    g.drawText(button.getButtonText(), button.getLocalBounds().reduced(4, 0), juce::Justification::centred, true);
}

void OnAirLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool shouldDrawButtonAsHighlighted, bool)
{
    const float h = static_cast<float>(button.getHeight());
    const bool on = button.getToggleState();
    auto pill = juce::Rectangle<float>(1.0f, (h - 18.0f) * 0.5f, 34.0f, 18.0f);

    g.setColour(on ? accent : panelAlt);
    g.fillRoundedRectangle(pill, 9.0f);
    g.setColour(on ? accent.darker(0.2f) : (shouldDrawButtonAsHighlighted ? outline.brighter(0.4f) : outline));
    g.drawRoundedRectangle(pill, 9.0f, 1.2f);

    g.setColour(on ? background : textMuted);
    const float knobX = on ? pill.getRight() - 9.0f : pill.getX() + 9.0f;
    g.fillEllipse(knobX - 7.0f, pill.getCentreY() - 7.0f, 14.0f, 14.0f);

    g.setColour(text);
    g.setFont(juce::Font(juce::FontOptions(13.0f)));
    g.drawText(button.getButtonText(), static_cast<int>(pill.getRight()) + 8, 0,
               button.getWidth() - static_cast<int>(pill.getRight()) - 8, button.getHeight(),
               juce::Justification::centredLeft, true);
}

void OnAirLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                       float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    auto track = juce::Rectangle<float>(static_cast<float>(x), cy - 2.0f, static_cast<float>(width), 4.0f);
    g.setColour(outline);
    g.fillRoundedRectangle(track, 2.0f);

    if (sliderPos > static_cast<float>(x))
    {
        g.setColour(accent);
        g.fillRoundedRectangle(track.withRight(sliderPos), 2.0f);
    }

    g.setColour(text);
    g.fillEllipse(sliderPos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
    g.setColour(accent);
    g.drawEllipse(sliderPos - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.5f);
}

void OnAirLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(panelAlt);
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(box.hasKeyboardFocus(false) ? accent : outline);
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(width) - 15.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
    arrow.lineTo(cx, cy + 2.5f);
    arrow.lineTo(cx + 4.0f, cy - 2.0f);
    g.setColour(textMuted);
    g.strokePath(arrow, juce::PathStrokeType(1.6f));
}

void OnAirLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(10, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont(getComboBoxFont(box));
}

void OnAirLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(panel);
    g.setColour(outline);
    g.drawRect(0, 0, width, height, 1);
}

juce::Font OnAirLookAndFeel::getTextButtonFont(juce::TextButton&, int)
{
    return juce::Font(juce::FontOptions(12.5f, juce::Font::bold));
}

juce::Font OnAirLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return juce::Font(juce::FontOptions(13.0f));
}

juce::Font OnAirLookAndFeel::getLabelFont(juce::Label&)
{
    return juce::Font(juce::FontOptions(13.0f));
}

juce::Font OnAirLookAndFeel::getPopupMenuFont()
{
    return juce::Font(juce::FontOptions(13.0f));
}

} 
