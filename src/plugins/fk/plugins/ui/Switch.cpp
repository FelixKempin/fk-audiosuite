#include "fk/plugins/ui/Switch.h"

#include "fk/plugins/i18n/Text.h"
#include "fk/plugins/ui/PluginTheme.h"

namespace fk::plugins::ui
{

Switch::Switch (juce::RangedAudioParameter& parameter)
    : attachment (parameter, button)
{
    button.setButtonText (parameter.getName (24));
    button.setTooltip (i18n::format (TRANS ("{name} on/off"), { { "name", parameter.getName (64) } }));
    addAndMakeVisible (button);
}

void Switch::resized()
{
    button.setBounds (getLocalBounds());
}

juce::ToggleButton& Switch::getButton() noexcept
{
    return button;
}

int Switch::getPreferredWidth() const
{
    // Pille (rund 34) plus Abstand, dahinter der Text in der Schrift aus drawToggleButton.
    constexpr int pillAndGaps = 46;
    const int textWidth =
        juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (12.0f)), button.getButtonText());
    return juce::jmax (theme::switchWidth, pillAndGaps + textWidth);
}

} // namespace fk::plugins::ui
