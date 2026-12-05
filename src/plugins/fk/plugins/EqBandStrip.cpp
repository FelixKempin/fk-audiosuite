#include "fk/plugins/EqBandStrip.h"

#include "fk/plugins/EqProcessor.h"
#include "fk/plugins/ui/Choice.h"
#include "fk/plugins/ui/Knob.h"
#include "fk/plugins/ui/PluginTheme.h"
#include "fk/plugins/ui/Switch.h"

namespace fk::plugins
{

namespace
{
constexpr int buttonHeight = 24;
constexpr int buttonWidth = 40;
} // namespace

const int EqBandStrip::preferredHeight = buttonHeight + ui::theme::spacingMedium + ui::theme::controlHeight;

EqBandStrip::EqBandStrip (EqProcessor& eqProcessor)
    : processor (eqProcessor)
{
    for (int band = 0; band < static_cast<int> (EqProcessor::numBands); ++band)
    {
        auto button = std::make_unique<juce::TextButton> (juce::String (band + 1));
        button->setClickingTogglesState (true);
        button->setRadioGroupId (1);
        button->onClick = [this, band] { selectedBand.setValue (band); };
        addAndMakeVisible (*button);
        bandButtons.push_back (std::move (button));
    }

    selectedBand.referTo (processor.getSelectedBand());
    selectedBand.addListener (this);
    showBand (getSelectedBand());
}

EqBandStrip::~EqBandStrip()
{
    selectedBand.removeListener (this);
}

int EqBandStrip::getSelectedBand() const
{
    return juce::jlimit (0, static_cast<int> (EqProcessor::numBands) - 1, static_cast<int> (selectedBand.getValue()));
}

void EqBandStrip::valueChanged (juce::Value&)
{
    showBand (getSelectedBand());
}

void EqBandStrip::showBand (int band)
{
    bandButtons[static_cast<std::size_t> (band)]->setToggleState (true, juce::dontSendNotification);
    controls.clear();

    // Hochpass steht in describeBands() vorn, die Bänder folgen.
    const auto description = EqProcessor::describeBands()[static_cast<std::size_t> (band) + 1];
    auto& parameters = processor.getParameterState();

    const auto addKnob = [this, &parameters] (const juce::String& id, const juce::String& name)
    {
        auto knob = std::make_unique<ui::Knob> (*parameters.getParameter (id));
        knob->setDisplayName (name);
        addAndMakeVisible (*knob);
        controls.push_back (std::move (knob));
    };

    const auto addChoice = [this, &parameters] (const juce::String& id, const juce::String& name)
    {
        auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (parameters.getParameter (id));
        jassert (parameter != nullptr);
        auto choice = std::make_unique<ui::Choice> (*parameter);
        choice->setDisplayName (name);
        addAndMakeVisible (*choice);
        controls.push_back (std::move (choice));
    };

    auto toggle = std::make_unique<ui::Switch> (*parameters.getParameter (description.enabledId));
    toggle->getButton().setButtonText (TRANS ("On"));
    addAndMakeVisible (*toggle);
    controls.push_back (std::move (toggle));

    addChoice (description.typeId, TRANS ("Type"));
    addKnob (description.frequencyId, TRANS ("Freq"));
    addKnob (description.gainId, TRANS ("Gain"));
    addKnob (description.qId, "Q");
    addChoice (description.placementId, TRANS ("Mode"));
    resized();
}

void EqBandStrip::resized()
{
    auto area = getLocalBounds();
    auto buttons = area.removeFromTop (buttonHeight);

    for (auto& button : bandButtons)
        button->setBounds (buttons.removeFromLeft (buttonWidth).reduced (2, 0));

    area.removeFromTop (ui::theme::spacingMedium);

    for (auto& control : controls)
    {
        int width = ui::theme::knobWidth;

        if (dynamic_cast<ui::Choice*> (control.get()) != nullptr)
            width = ui::theme::choiceWidth;
        else if (const auto* toggle = dynamic_cast<ui::Switch*> (control.get()))
            width = toggle->getPreferredWidth();

        control->setBounds (area.removeFromLeft (width).withHeight (ui::theme::controlHeight));
        area.removeFromLeft (ui::theme::spacingMedium);
    }
}

} // namespace fk::plugins
