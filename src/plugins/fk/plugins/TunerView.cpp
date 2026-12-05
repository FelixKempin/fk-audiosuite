#include "fk/plugins/TunerView.h"

#include "fk/plugins/ToolProcessors.h"
#include "fk/plugins/ui/PluginTheme.h"

namespace fk::plugins
{

namespace
{
constexpr float inTuneCents = 3.0f;
} // namespace

TunerView::TunerView (TunerProcessor& tunerProcessor)
    : processor (tunerProcessor)
{
    startTimerHz (30);
}

void TunerView::timerCallback()
{
    const auto reading = processor.getReading();
    hasNote = reading.hasNote;

    if (hasNote)
    {
        // Bei einer neuen Note springt der Zeiger, sonst gleitet er.
        shownCents = reading.name == noteName ? shownCents + 0.35f * (reading.cents - shownCents) : reading.cents;
        noteName = reading.name;
        frequencyHz = reading.frequencyHz;
    }

    repaint();
}

void TunerView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (8.0f);
    const bool inTune = hasNote && std::abs (shownCents) <= inTuneCents;
    const auto active = inTune ? ui::theme::meterLow : ui::theme::textPrimary;

    // Notenname.
    g.setColour (hasNote ? active : ui::theme::textDisabled);
    g.setFont (juce::Font (juce::FontOptions (56.0f, juce::Font::bold)));
    g.drawText (
        hasNote ? noteName : juce::String::fromUTF8 ("–"), area.removeFromTop (72.0f), juce::Justification::centred);

    // Skala −50 bis +50 Cent mit Strichen alle 10 Cent.
    auto scale = area.removeFromTop (44.0f).reduced (24.0f, 0.0f);
    const float centreX = scale.getCentreX();
    const float halfWidth = scale.getWidth() * 0.5f;
    g.setColour (ui::theme::backgroundInput);
    g.fillRoundedRectangle (scale.withSizeKeepingCentre (scale.getWidth(), 10.0f), 5.0f);
    g.setColour (ui::theme::meterLow.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (
        centreX - halfWidth * inTuneCents / 50.0f, scale.getCentreY() - 5.0f, halfWidth * inTuneCents / 25.0f, 10.0f));

    for (int tick = -50; tick <= 50; tick += 10)
    {
        const float x = centreX + halfWidth * static_cast<float> (tick) / 50.0f;
        g.setColour (tick == 0 ? ui::theme::textPrimary : ui::theme::borderStrong);
        g.drawVerticalLine (juce::roundToInt (x),
                            scale.getCentreY() - (tick == 0 ? 16.0f : 10.0f),
                            scale.getCentreY() + (tick == 0 ? 16.0f : 10.0f));
    }

    if (hasNote)
    {
        const float x = centreX + halfWidth * juce::jlimit (-50.0f, 50.0f, shownCents) / 50.0f;
        g.setColour (active);
        g.fillRoundedRectangle (x - 3.0f, scale.getY(), 6.0f, scale.getHeight(), 3.0f);
    }

    // Abweichung und Frequenz.
    g.setColour (ui::theme::textSecondary);
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    const auto text = hasNote ? juce::String (shownCents >= 0.0f ? "+" : "") +
                                    juce::String (juce::roundToInt (shownCents)) + " ct   " +
                                    juce::String (frequencyHz, 1) + " Hz"
                              : TRANS ("Play a single note");
    g.drawText (text, area.removeFromTop (22.0f), juce::Justification::centred);
}

} // namespace fk::plugins
