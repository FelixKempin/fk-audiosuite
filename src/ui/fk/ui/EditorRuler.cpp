#include "fk/ui/EditorRuler.h"

#include "fk/ui/Theme.h"

#include <cmath>

namespace fk::ui
{

namespace
{
/// Projektzeit als m:ss oder m:ss.cc, je nachdem wie fein die Marken liegen.
juce::String formatTime (double seconds, double step)
{
    const int minutes = static_cast<int> (seconds / 60.0);
    const double rest = seconds - minutes * 60.0;

    if (step >= 1.0)
        return juce::String (minutes) + ":" + juce::String (juce::roundToInt (rest)).paddedLeft ('0', 2);

    return juce::String (minutes) + ":" +
           juce::String (rest, step >= 0.1 ? 1 : 2).paddedLeft ('0', step >= 0.1 ? 4 : 5);
}
} // namespace

EditorRuler::EditorRuler (services::TransportService& transportService, services::TimelineService& timelineService)
    : transport (transportService)
    , timeline (timelineService)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip (TRANS ("Bars and project time. Click or drag to move the play position"));
}

void EditorRuler::setPlayheadSeconds (std::optional<double> seconds)
{
    if (playheadSeconds == seconds)
        return;

    playheadSeconds = seconds;
    repaint();
}

void EditorRuler::paint (juce::Graphics& g)
{
    g.fillAll (theme::backgroundPanel);

    if (! xToSeconds || ! secondsToX || getWidth() < 2)
        return;

    const auto width = static_cast<double> (getWidth());
    const auto from = juce::jmax (0.0, xToSeconds (0.0));
    const auto to = xToSeconds (width);

    if (! (to > from))
        return;

    const int half = getHeight() / 2;
    const auto secondsPerPixel = (to - from) / width;
    g.setFont (juce::FontOptions (10.0f));

    // Oben: Takte und Schläge. Taktnummern nur, wo Platz ist.
    const auto lines = timeline.getGridLines (
        from, to, services::GridResolution::beat(), theme::minGridSpacingPixels * secondsPerPixel);
    int lastLabelRight = -1000;

    for (const auto& line : lines)
    {
        const int x = juce::roundToInt (secondsToX (line.seconds));
        g.setColour (line.isBarStart ? theme::gridBar : theme::gridBeat);
        g.drawVerticalLine (x, line.isBarStart ? 0.0f : static_cast<float> (half - 5), static_cast<float> (half));

        if (line.isBarStart && x > lastLabelRight + 6)
        {
            const auto text = juce::String (line.barNumber);
            g.setColour (theme::textPrimary);
            g.drawText (text, x + 3, 0, 40, half, juce::Justification::centredLeft);
            lastLabelRight = x + 3 + 7 * text.length();
        }
    }

    // Unten: Projektzeit, Schritte so, dass mindestens 64 Pixel zwischen zwei Marken liegen.
    double step = 600.0;

    for (const double candidate :
         { 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0 })
        if (candidate / secondsPerPixel >= 64.0)
        {
            step = candidate;
            break;
        }

    g.setColour (theme::textSecondary);

    for (double t = std::ceil (from / step) * step; t < to; t += step)
    {
        const int x = juce::roundToInt (secondsToX (t));
        g.drawVerticalLine (x, static_cast<float> (getHeight() - 5), static_cast<float> (getHeight()));
        g.drawText (formatTime (t, step), x + 3, half, 60, getHeight() - half, juce::Justification::centredLeft);
    }

    g.setColour (theme::borderSubtle);
    g.drawHorizontalLine (half, 0.0f, static_cast<float> (getWidth()));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, static_cast<float> (getWidth()));

    // Abspielposition: Marke über die ganze Höhe, Griff oben.
    if (playheadSeconds)
    {
        const auto x = static_cast<float> (secondsToX (*playheadSeconds));

        if (x >= -8.0f && x <= static_cast<float> (getWidth()) + 8.0f)
        {
            g.setColour (theme::textPrimary);
            g.fillRect (x - 0.5f, 0.0f, 1.5f, static_cast<float> (getHeight()));
            juce::Path handle;
            handle.addTriangle (x - 6.0f, 0.0f, x + 6.5f, 0.0f, x + 0.25f, 9.0f);
            g.fillPath (handle);
        }
    }
}

void EditorRuler::movePlayheadTo (int x)
{
    if (xToSeconds)
        transport.setPositionSeconds (
            juce::jmax (0.0, xToSeconds (static_cast<double> (juce::jlimit (0, getWidth(), x)))));
}

void EditorRuler::mouseDown (const juce::MouseEvent& event)
{
    movePlayheadTo (event.x);
}

void EditorRuler::mouseDrag (const juce::MouseEvent& event)
{
    movePlayheadTo (event.x);
}

} // namespace fk::ui
