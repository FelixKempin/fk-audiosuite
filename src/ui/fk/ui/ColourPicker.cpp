#include "fk/ui/ColourPicker.h"

#include "fk/ui/Theme.h"

namespace fk::ui
{

namespace
{
constexpr int pickerWidth = 280;
constexpr int pickerHeight = 330;
constexpr int buttonHeight = 26;
} // namespace

ColourPicker::ColourPicker (juce::Colour initial, std::function<void (juce::Colour)> onApplied)
    : applied (std::move (onApplied))
{
    selector.setCurrentColour (initial.withAlpha (1.0f), juce::dontSendNotification);
    selector.setColour (juce::ColourSelector::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (selector);

    applyButton.setButtonText (TRANS ("Apply"));
    applyButton.setTooltip (TRANS ("Use this color"));
    applyButton.onClick = [this] { apply(); };
    addAndMakeVisible (applyButton);

    setSize (pickerWidth, pickerHeight);
}

juce::Colour ColourPicker::getCurrentColour() const
{
    return selector.getCurrentColour().withAlpha (1.0f);
}

void ColourPicker::setCurrentColour (juce::Colour colour)
{
    selector.setCurrentColour (colour.withAlpha (1.0f), juce::dontSendNotification);
}

void ColourPicker::apply()
{
    const auto colour = getCurrentColour();
    const auto callback = applied; // das Übernehmen kann diese Komponente zerstören (Sprechblase schließt)

    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();

    if (callback)
        callback (colour);
}

void ColourPicker::resized()
{
    auto area = getLocalBounds().reduced (theme::spacingSmall);
    applyButton.setBounds (area.removeFromBottom (buttonHeight));
    area.removeFromBottom (theme::spacingSmall);
    selector.setBounds (area);
}

void ColourPicker::show (juce::Rectangle<int> screenArea,
                         juce::Colour initial,
                         std::function<void (juce::Colour)> onApplied)
{
    juce::CallOutBox::launchAsynchronously (
        std::make_unique<ColourPicker> (initial, std::move (onApplied)), screenArea, nullptr);
}

} // namespace fk::ui
