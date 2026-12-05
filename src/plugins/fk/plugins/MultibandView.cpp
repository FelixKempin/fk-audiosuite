#include "fk/plugins/MultibandView.h"

#include "fk/plugins/MultibandCompressorProcessor.h"
#include "fk/plugins/ui/PluginTheme.h"

namespace fk::plugins
{

namespace
{
constexpr float minDb = -72.0f;
constexpr float maxDb = 0.0f;
constexpr float nameHeight = 18.0f;
constexpr float maxShownReductionDb = 24.0f;
constexpr float minBandRatio = 1.3f; ///< zwei Trennfrequenzen liegen mindestens so weit auseinander

const std::array<juce::Colour, 4> bandColours {
    ui::theme::accent, ui::theme::meterLow, ui::theme::meterMid, ui::theme::meterHigh
};
} // namespace

MultibandView::MultibandView (MultibandCompressorProcessor& owner)
    : processor (owner)
    , spectrum (owner.getSpectrumAnalyser())
{
    spectrum.setDecibelRange (minDb, maxDb);
    spectrum.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (spectrum);

    auto& state = processor.getParameterState();

    for (std::size_t i = 0; i < crossovers.size(); ++i)
        crossovers[i] = state.getParameter (MultibandCompressorProcessor::crossoverParameterId (i));

    for (std::size_t band = 0; band < numBands; ++band)
    {
        thresholds[band] = state.getParameter (MultibandCompressorProcessor::bandParameterId (band, "Threshold"));
        solos[band] = state.getParameter (MultibandCompressorProcessor::bandParameterId (band, "Solo"));
        bypasses[band] = state.getParameter (MultibandCompressorProcessor::bandParameterId (band, "Bypass"));
    }

    startTimerHz (30);
}

void MultibandView::resized()
{
    spectrum.setBounds (getLocalBounds());
}

float MultibandView::valueOf (juce::RangedAudioParameter* parameter) const
{
    return parameter != nullptr ? parameter->convertFrom0to1 (parameter->getValue()) : 0.0f;
}

void MultibandView::setValue (juce::RangedAudioParameter* parameter, float value)
{
    if (parameter != nullptr)
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

juce::Rectangle<float> MultibandView::bandArea (std::size_t band) const
{
    const auto scale = spectrum.getScale();
    const float left = band == 0 ? scale.bounds.getX() : scale.xForHz (valueOf (crossovers[band - 1]));
    const float right = band + 1 == numBands ? scale.bounds.getRight() : scale.xForHz (valueOf (crossovers[band]));
    return { left, scale.bounds.getY(), juce::jmax (0.0f, right - left), scale.bounds.getHeight() };
}

void MultibandView::timerCallback()
{
    // Die Absenkung fällt in der Anzeige etwas träger ab, damit kurze Ausschläge lesbar bleiben.
    for (std::size_t band = 0; band < numBands; ++band)
    {
        const float reduction = -processor.getBandReductionDb (band);
        shownReduction[band] = reduction > shownReduction[band]
                                   ? reduction
                                   : shownReduction[band] + 0.25f * (reduction - shownReduction[band]);
    }

    repaint();
}

void MultibandView::paintOverChildren (juce::Graphics& g)
{
    const auto scale = spectrum.getScale();
    const bool anySolo = std::ranges::any_of (solos, [this] (auto* solo) { return valueOf (solo) > 0.5f; });
    g.setFont (juce::FontOptions (11.0f));

    for (std::size_t band = 0; band < numBands; ++band)
    {
        const auto area = bandArea (band);
        const bool bypassed = valueOf (bypasses[band]) > 0.5f;
        const bool soloed = valueOf (solos[band]) > 0.5f;
        const bool silent = anySolo && ! soloed;
        const auto colour = bypassed || silent ? ui::theme::textDisabled : bandColours[band];

        // Feld des Bandes.
        g.setColour (colour.withAlpha (bypassed || silent ? 0.05f : 0.10f));
        g.fillRect (area);

        // Schwelle: Linie über die Breite des Bandes, darüber wird abgesenkt.
        const float thresholdY = scale.yForDb (valueOf (thresholds[band]));

        if (! bypassed)
        {
            g.setColour (colour.withAlpha (0.10f));
            g.fillRect (area.withBottom (thresholdY));
            g.setColour (
                colour.withAlpha (dragged.kind == Target::Kind::threshold && dragged.index == band ? 1.0f : 0.85f));
            g.fillRect (area.getX() + 2.0f, thresholdY - 1.0f, juce::jmax (0.0f, area.getWidth() - 4.0f), 2.0f);

            if (area.getWidth() > 64.0f)
                g.drawText (juce::String (valueOf (thresholds[band]), 1) + " dB",
                            area.withY (thresholdY - 15.0f).withHeight (13.0f).reduced (6.0f, 0.0f),
                            juce::Justification::centredRight);
        }

        // Absenkung: Balken von oben, so lang wie die Absenkung in dB.
        if (shownReduction[band] > 0.05f && ! bypassed)
        {
            const float height =
                juce::jmin (1.0f, shownReduction[band] / maxShownReductionDb) * (area.getHeight() - nameHeight) * 0.6f;
            const auto bar = juce::Rectangle<float> (area.getCentreX() - juce::jmin (16.0f, area.getWidth() / 4.0f),
                                                     area.getY() + nameHeight,
                                                     juce::jmin (32.0f, area.getWidth() / 2.0f),
                                                     height);
            g.setColour (ui::theme::meterHigh.withAlpha (0.85f));
            g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (ui::theme::textPrimary);
            g.drawText ("-" + juce::String (shownReduction[band], 1),
                        bar.withY (bar.getBottom() + 2.0f).withHeight (13.0f).expanded (20.0f, 0.0f),
                        juce::Justification::centred);
        }

        // Name mit Solo- und Bypass-Zustand.
        auto name = juce::translate (MultibandCompressorProcessor::bandName (band));

        if (soloed)
            name << "  S";

        if (bypassed)
            name << "  " << TRANS ("off");

        g.setColour (soloed ? ui::theme::solo : colour);
        g.drawText (name, area.withHeight (nameHeight).reduced (4.0f, 0.0f), juce::Justification::centred);
    }

    // Trennlinien mit Frequenz.
    for (std::size_t i = 0; i < crossovers.size(); ++i)
    {
        const float hz = valueOf (crossovers[i]);
        const float x = scale.xForHz (hz);
        const bool active = dragged.kind == Target::Kind::crossover && dragged.index == i;
        g.setColour (active ? ui::theme::textPrimary : ui::theme::textSecondary);
        g.fillRect (x - 0.75f, scale.bounds.getY(), 1.5f, scale.bounds.getHeight());
        juce::Path grip;
        grip.addRoundedRectangle (x - 4.0f, scale.bounds.getBottom() - 34.0f, 8.0f, 20.0f, 3.0f);
        g.fillPath (grip);
        g.setColour (ui::theme::textPrimary);
        g.drawText (hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz"
                                  : juce::String (juce::roundToInt (hz)) + " Hz",
                    juce::Rectangle<float> (x + 7.0f, scale.bounds.getBottom() - 32.0f, 60.0f, 14.0f),
                    juce::Justification::centredLeft);
    }
}

MultibandView::Target MultibandView::targetAt (juce::Point<float> position) const
{
    const auto scale = spectrum.getScale();

    for (std::size_t i = 0; i < crossovers.size(); ++i)
        if (std::abs (scale.xForHz (valueOf (crossovers[i])) - position.x) <= 5.0f)
            return { Target::Kind::crossover, i };

    for (std::size_t band = 0; band < numBands; ++band)
    {
        const auto area = bandArea (band);

        if (! area.contains (position))
            continue;

        if (position.y <= area.getY() + nameHeight)
            return { Target::Kind::name, band };

        if (std::abs (scale.yForDb (valueOf (thresholds[band])) - position.y) <= 6.0f)
            return { Target::Kind::threshold, band };
    }

    return {};
}

void MultibandView::mouseMove (const juce::MouseEvent& event)
{
    switch (targetAt (event.position).kind)
    {
        case Target::Kind::crossover:
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            break;
        case Target::Kind::threshold:
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            break;
        case Target::Kind::name:
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            break;
        case Target::Kind::none:
            setMouseCursor (juce::MouseCursor::NormalCursor);
            break;
    }
}

void MultibandView::mouseDown (const juce::MouseEvent& event)
{
    dragged = targetAt (event.position);

    if (dragged.kind == Target::Kind::crossover && crossovers[dragged.index] != nullptr)
        crossovers[dragged.index]->beginChangeGesture();
    else if (dragged.kind == Target::Kind::threshold && thresholds[dragged.index] != nullptr)
        thresholds[dragged.index]->beginChangeGesture();
}

void MultibandView::mouseDrag (const juce::MouseEvent& event)
{
    const auto scale = spectrum.getScale();

    if (dragged.kind == Target::Kind::crossover)
    {
        // Zwischen den Nachbarn bleiben, mit Mindestabstand.
        const float lowest = dragged.index == 0 ? 30.0f : valueOf (crossovers[dragged.index - 1]) * minBandRatio;
        const float highest =
            dragged.index + 1 == crossovers.size() ? 16000.0f : valueOf (crossovers[dragged.index + 1]) / minBandRatio;

        if (lowest <= highest)
            setValue (crossovers[dragged.index], juce::jlimit (lowest, highest, scale.hzForX (event.position.x)));
    }
    else if (dragged.kind == Target::Kind::threshold)
        setValue (thresholds[dragged.index], juce::jlimit (-60.0f, 0.0f, scale.dbForY (event.position.y)));

    repaint();
}

void MultibandView::mouseUp (const juce::MouseEvent& event)
{
    if (dragged.kind == Target::Kind::crossover && crossovers[dragged.index] != nullptr)
        crossovers[dragged.index]->endChangeGesture();
    else if (dragged.kind == Target::Kind::threshold && thresholds[dragged.index] != nullptr)
        thresholds[dragged.index]->endChangeGesture();
    else if (dragged.kind == Target::Kind::name && ! event.mouseWasDraggedSinceMouseDown() &&
             event.getNumberOfClicks() == 1)
    {
        // Klick auf den Namen: Solo an oder aus.
        if (auto* solo = solos[dragged.index])
        {
            solo->beginChangeGesture();
            solo->setValueNotifyingHost (solo->getValue() > 0.5f ? 0.0f : 1.0f);
            solo->endChangeGesture();
        }
    }

    dragged = {};
    repaint();
}

void MultibandView::mouseDoubleClick (const juce::MouseEvent& event)
{
    const auto target = targetAt (event.position);

    // Doppelklick auf den Namen: Bypass an oder aus (das Solo des ersten Klicks wieder zurück).
    if (target.kind == Target::Kind::name)
    {
        if (auto* solo = solos[target.index])
            solo->setValueNotifyingHost (0.0f);

        if (auto* bypass = bypasses[target.index])
        {
            bypass->beginChangeGesture();
            bypass->setValueNotifyingHost (bypass->getValue() > 0.5f ? 0.0f : 1.0f);
            bypass->endChangeGesture();
        }
    }
    else if (target.kind == Target::Kind::threshold && thresholds[target.index] != nullptr)
        thresholds[target.index]->setValueNotifyingHost (thresholds[target.index]->getDefaultValue());
}

} // namespace fk::plugins
