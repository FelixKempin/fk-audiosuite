#pragma once

#include "fk/services/TimelineService.h"
#include "fk/services/TransportService.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>

namespace fk::ui
{

/// Lineal über einem Editor (Sample-Editor, Key-Editor): oben Takte und Schläge des Projekts,
/// darunter die Projektzeit, dazu die Abspielposition als Marke. Klicken oder Ziehen setzt die
/// Abspielposition.
///
/// Der Editor sagt, wie Pixel und Projektzeit zusammenhängen (mit Rollen und Zoom, im Key-Editor
/// über die Tempospur); das Lineal kennt nur Projektsekunden.
class EditorRuler final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int preferredHeight = 30;

    EditorRuler (services::TransportService& transportService, services::TimelineService& timelineService);

    /// x im Lineal → Projektsekunden und zurück. Beide müssen gesetzt sein, sonst bleibt das Lineal leer.
    std::function<double (double x)> xToSeconds;
    std::function<double (double seconds)> secondsToX;

    /// Abspielposition in Projektsekunden; leer = keine Marke.
    void setPlayheadSeconds (std::optional<double> seconds);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;

private:
    void movePlayheadTo (int x);

    services::TransportService& transport;
    services::TimelineService& timeline;
    std::optional<double> playheadSeconds;
};

} // namespace fk::ui
