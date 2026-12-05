// Warp-Ansicht des Sample-Editors: Marker heften Stellen der Aufnahme an neue Zeiten.

#include "fk/plugins/i18n/Text.h"
#include "fk/ui/SampleEditor.h"
#include "fk/ui/Theme.h"

#include <cmath>

namespace fk::ui
{

void SampleEditor::loadWarp()
{
    if (draggedMarker >= 0)
        return; // mitten im Ziehen gilt der Stand der Anzeige

    markers.clear();
    sourceLength = 0.0;
    warpedEnd = 0.0;

    if (info)
    {
        sourceLength = audioEdit.getSourceLengthSeconds (clipId);
        warpedEnd = audioEdit.getWarpedLengthSeconds (clipId);

        if (auto stored = audioEdit.getWarpMarkers (clipId))
            markers = std::move (*stored);
    }

    rebuildWarpMap();
}

std::vector<dsp::warp::WarpMarker> SampleEditor::markersWithEnd() const
{
    // Das Ende der Aufnahme ist wie ein Marker geheftet: Wer einen Marker zieht, dehnt die eine
    // Seite und staucht die andere (Gummiband), das Ende wandert nicht mit.
    auto all = markers;
    all.push_back ({ sourceLength, warpedEnd });
    return all;
}

void SampleEditor::rebuildWarpMap()
{
    warpMap = dsp::warp::WarpMap (sourceLength);

    // Ungültige Marker (sollte es nicht geben) zeigen wir unverbogen.
    if (! markers.empty() && ! warpMap.setMarkers (markersWithEnd()))
        warpMap = dsp::warp::WarpMap (sourceLength);
}

void SampleEditor::commitWarp()
{
    const auto result =
        markers.empty() ? audioEdit.clearWarp (clipId) : audioEdit.setWarpMarkers (clipId, markersWithEnd());

    if (! result)
        reportError (result.error());

    refresh(); // bei einem Fehler zurück auf den gespeicherten Stand
}

void SampleEditor::findOnsets()
{
    if (! info)
        return;

    juce::MouseCursor::showWaitCursor();
    auto found = audioEdit.detectOnsets (clipId, static_cast<float> (sensitivitySlider.getValue() / 100.0));
    juce::MouseCursor::hideWaitCursor();

    if (! found)
    {
        reportError (found.error());
        return;
    }

    onsets = std::move (*found);
    updateInfoText();
    repaint();
}

void SampleEditor::quantizeToGrid()
{
    if (! info)
        return;

    // Rasterabstand in Vierteln, Reihenfolge wie die Einträge der Auswahl.
    constexpr double beats[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
    const auto choice = static_cast<std::size_t> (juce::jlimit (0, 5, gridBox.getSelectedItemIndex()));
    const auto gridSeconds = 60.0 / juce::jmax (1.0, timeline.getTempoBpm()) * beats[choice];

    // Das Raster des Projekts in der Zeit der Datei: Der Clip beginnt bei startSeconds mit dem
    // Versatz offsetSeconds und läuft mit speedRatio.
    const auto grid = gridSeconds * info->speedRatio;
    auto offset = std::fmod (info->offsetSeconds - info->startSeconds * info->speedRatio, grid);

    if (offset < 0.0)
        offset += grid;

    juce::MouseCursor::showWaitCursor();
    const auto sensitivity = static_cast<float> (sensitivitySlider.getValue() / 100.0);
    const auto result = audioEdit.quantizeAudio (
        clipId, grid, offset, static_cast<float> (strengthSlider.getValue() / 100.0), sensitivity);

    if (result)
        if (auto found = audioEdit.detectOnsets (clipId, sensitivity))
            onsets = std::move (*found);

    juce::MouseCursor::hideWaitCursor();

    if (! result)
        reportError (result.error());

    refresh();
}

int SampleEditor::getWarpMarkerX (int index) const
{
    if (index < 0 || index >= static_cast<int> (markers.size()))
        return -1;

    return xForSeconds (clipTimeOfWarped (markers[static_cast<std::size_t> (index)].warpedSeconds));
}

int SampleEditor::markerAt (int x) const
{
    int found = -1;
    int nearest = 6;

    for (int i = 0; i < static_cast<int> (markers.size()); ++i)
        if (const int distance = std::abs (getWarpMarkerX (i) - x); distance < nearest)
        {
            nearest = distance;
            found = i;
        }

    return found;
}

void SampleEditor::paintWarp (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area);

    // Gefundene Einschwinger: dünne Linien, dort wo sie jetzt erklingen.
    g.setColour (theme::textSecondary.withAlpha (0.55f));

    for (const auto onset : onsets)
        g.drawVerticalLine (xForSeconds (clipTimeOfSource (onset)),
                            static_cast<float> (area.getY()),
                            static_cast<float> (area.getBottom()));

    // Streckung je Abschnitt, wenn Platz ist: 100 % = wie aufgenommen, mehr = gedehnt.
    if (! markers.empty())
    {
        g.setFont (juce::FontOptions (10.0f));
        double previousSource = 0.0;

        for (std::size_t i = 0; i <= markers.size(); ++i)
        {
            const double nextSource = i < markers.size() ? markers[i].sourceSeconds : sourceLength;
            const int x1 = xForSeconds (clipTimeOfSource (previousSource));
            const int x2 = xForSeconds (clipTimeOfSource (nextSource));

            if (x2 - x1 > 44)
            {
                const double stretch = warpMap.stretchAt ((previousSource + nextSource) / 2.0);
                g.setColour (std::abs (stretch - 1.0) < 0.005 ? theme::textSecondary : theme::solo);
                g.drawText (juce::String (juce::roundToInt (stretch * 100.0)) + " %",
                            x1,
                            area.getY() + 12,
                            x2 - x1,
                            12,
                            juce::Justification::centred);
            }

            previousSource = nextSource;
        }
    }

    // Marker: Linie mit Griff oben.
    for (int i = 0; i < static_cast<int> (markers.size()); ++i)
    {
        const auto x = static_cast<float> (getWarpMarkerX (i));
        g.setColour (i == draggedMarker ? theme::textPrimary : theme::solo);
        g.fillRect (x - 0.5f, static_cast<float> (area.getY()), 2.0f, static_cast<float> (area.getHeight()));
        juce::Path handle;
        handle.addTriangle (x - 6.0f,
                            static_cast<float> (area.getY()),
                            x + 7.0f,
                            static_cast<float> (area.getY()),
                            x + 0.5f,
                            static_cast<float> (area.getY()) + 10.0f);
        g.fillPath (handle);
    }
}

} // namespace fk::ui
