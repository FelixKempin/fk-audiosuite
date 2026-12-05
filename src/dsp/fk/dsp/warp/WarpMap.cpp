#include "fk/dsp/warp/WarpMap.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::warp
{

namespace
{
constexpr double epsilon = 1e-9;

/// Baut die Heftpunkte: Anfang, Marker, Ende. Ein Marker am Ende ersetzt das feste Ende.
std::vector<WarpMarker> buildPoints (std::span<const WarpMarker> markers, double sourceLength)
{
    std::vector<WarpMarker> points { { 0.0, 0.0 } };

    for (const WarpMarker& marker : markers)
    {
        if (marker.sourceSeconds <= epsilon)
            points[0] = { 0.0, marker.warpedSeconds };
        else
            points.push_back (marker);
    }

    if (points.back().sourceSeconds < sourceLength - epsilon)
    {
        // Hinter dem letzten Marker läuft die Aufnahme in Originalgeschwindigkeit weiter.
        const WarpMarker last = points.back();
        points.push_back ({ sourceLength, last.warpedSeconds + (sourceLength - last.sourceSeconds) });
    }

    return points;
}
} // namespace

WarpMap::WarpMap (double sourceLengthSeconds)
    : sourceLength (std::max (0.0, sourceLengthSeconds))
    , points (buildPoints ({}, sourceLength))
{
}

bool WarpMap::isValid (std::span<const WarpMarker> candidates, double sourceLengthSeconds) noexcept
{
    double previousSource = -1.0;

    for (const WarpMarker& marker : candidates)
    {
        if (marker.sourceSeconds < 0.0 || marker.sourceSeconds > sourceLengthSeconds + epsilon ||
            marker.sourceSeconds <= previousSource)
            return false;

        previousSource = marker.sourceSeconds;
    }

    const auto all = buildPoints (candidates, sourceLengthSeconds);

    for (std::size_t i = 1; i < all.size(); ++i)
    {
        const double source = all[i].sourceSeconds - all[i - 1].sourceSeconds;
        const double warped = all[i].warpedSeconds - all[i - 1].warpedSeconds;

        if (source <= epsilon)
            continue;

        if (warped <= 0.0 || warped / source > maxStretch + epsilon || warped / source < 1.0 / maxStretch - epsilon)
            return false;
    }

    return true;
}

bool WarpMap::setMarkers (std::vector<WarpMarker> newMarkers)
{
    std::ranges::sort (newMarkers, {}, &WarpMarker::sourceSeconds);

    if (! isValid (newMarkers, sourceLength))
        return false;

    markers = std::move (newMarkers);
    points = buildPoints (markers, sourceLength);
    return true;
}

const std::vector<WarpMarker>& WarpMap::getMarkers() const noexcept
{
    return markers;
}

std::vector<WarpMarker> WarpMap::anchors() const
{
    return points;
}

double WarpMap::toWarped (double sourceSeconds) const noexcept
{
    if (points.size() < 2)
        return sourceSeconds;

    // Der Abschnitt, in dem die Stelle liegt; davor und dahinter gilt der erste bzw. letzte Abschnitt weiter.
    std::size_t i = 1;

    while (i + 1 < points.size() && sourceSeconds > points[i].sourceSeconds)
        ++i;

    const WarpMarker& a = points[i - 1];
    const WarpMarker& b = points[i];
    const double span = b.sourceSeconds - a.sourceSeconds;
    return span > epsilon
               ? a.warpedSeconds + (sourceSeconds - a.sourceSeconds) * (b.warpedSeconds - a.warpedSeconds) / span
               : a.warpedSeconds;
}

double WarpMap::toSource (double warpedSeconds) const noexcept
{
    if (points.size() < 2)
        return warpedSeconds;

    std::size_t i = 1;

    while (i + 1 < points.size() && warpedSeconds > points[i].warpedSeconds)
        ++i;

    const WarpMarker& a = points[i - 1];
    const WarpMarker& b = points[i];
    const double span = b.warpedSeconds - a.warpedSeconds;
    return span > epsilon
               ? a.sourceSeconds + (warpedSeconds - a.warpedSeconds) * (b.sourceSeconds - a.sourceSeconds) / span
               : a.sourceSeconds;
}

double WarpMap::stretchAt (double sourceSeconds) const noexcept
{
    if (points.size() < 2)
        return 1.0;

    std::size_t i = 1;

    while (i + 1 < points.size() && sourceSeconds >= points[i].sourceSeconds)
        ++i;

    const double span = points[i].sourceSeconds - points[i - 1].sourceSeconds;
    return span > epsilon ? (points[i].warpedSeconds - points[i - 1].warpedSeconds) / span : 1.0;
}

double WarpMap::getSourceLength() const noexcept
{
    return sourceLength;
}

double WarpMap::getWarpedLength() const noexcept
{
    return points.empty() ? 0.0 : points.back().warpedSeconds - points.front().warpedSeconds;
}

std::vector<WarpMarker> quantizeOnsets (std::span<const double> onsets,
                                        double sourceLengthSeconds,
                                        double grid,
                                        double gridOffset,
                                        float strength,
                                        double maxMoveSeconds)
{
    std::vector<WarpMarker> markers;

    if (grid <= 0.0)
        return markers;

    const double amount = std::clamp (static_cast<double> (strength), 0.0, 1.0);

    for (const double onset : onsets)
    {
        if (onset <= epsilon || onset >= sourceLengthSeconds - epsilon)
            continue;

        const double line = gridOffset + std::round ((onset - gridOffset) / grid) * grid;
        const double move = line - onset;
        const WarpMarker marker { onset, std::abs (move) <= maxMoveSeconds ? onset + amount * move : onset };

        // Nur aufnehmen, wenn die Marker damit gültig bleiben (kein Überholen, kein zu starkes Strecken).
        markers.push_back (marker);

        if (! WarpMap::isValid (markers, sourceLengthSeconds))
            markers.pop_back();
    }

    return markers;
}

} // namespace fk::dsp::warp
