#pragma once

#include <span>
#include <vector>

namespace fk::dsp::warp
{

/// Ein Warp-Marker: Die Stelle sourceSeconds der Aufnahme soll bei warpedSeconds erklingen.
struct WarpMarker
{
    double sourceSeconds = 0.0;
    double warpedSeconds = 0.0;

    [[nodiscard]] bool operator== (const WarpMarker&) const = default;
};

/// Die Zeitverbiegung eines Audio-Clips: Marker heften Stellen der Aufnahme an neue Zeiten,
/// dazwischen wird gleichmäßig gestreckt oder gestaucht (wie ein Gummiband zwischen Nadeln).
///
/// Anfang (0 → 0) und Ende (Länge → Länge) sind immer geheftet, auch ohne Marker; ein Marker am
/// Ende darf das Ende verschieben und macht den Clip länger oder kürzer. Marker müssen in beiden
/// Zeiten aufsteigen (kein Material darf sich überholen), und kein Abschnitt darf stärker als
/// vierfach gestreckt oder gestaucht werden: Das hält die Klangqualität des Streckens in Grenzen.
///
/// Reine Rechnung ohne Audio: Das Strecken selbst macht die Engine nach dieser Abbildung.
class WarpMap final
{
public:
    static constexpr double maxStretch = 4.0;

    explicit WarpMap (double sourceLengthSeconds);

    /// Setzt alle Marker (ohne die festen Enden). false und unverändert, wenn sie ungültig sind.
    [[nodiscard]] bool setMarkers (std::vector<WarpMarker> markers);

    /// Die Marker, wie gesetzt, nach Quellzeit sortiert.
    [[nodiscard]] const std::vector<WarpMarker>& getMarkers() const noexcept;

    /// Wo eine Stelle der Aufnahme erklingt.
    [[nodiscard]] double toWarped (double sourceSeconds) const noexcept;

    /// Welche Stelle der Aufnahme zu einem Zeitpunkt erklingt (Umkehrung).
    [[nodiscard]] double toSource (double warpedSeconds) const noexcept;

    /// Streckfaktor an einer Stelle der Aufnahme: 2 = doppelt so lang (halbes Tempo).
    [[nodiscard]] double stretchAt (double sourceSeconds) const noexcept;

    [[nodiscard]] double getSourceLength() const noexcept;
    [[nodiscard]] double getWarpedLength() const noexcept;

    /// Ob diese Marker für eine Aufnahme dieser Länge erlaubt sind.
    [[nodiscard]] static bool isValid (std::span<const WarpMarker> markers, double sourceLengthSeconds) noexcept;

private:
    /// Alle Heftpunkte einschließlich Anfang und Ende.
    [[nodiscard]] std::vector<WarpMarker> anchors() const;

    double sourceLength = 0.0;
    std::vector<WarpMarker> markers;
    std::vector<WarpMarker> points; ///< anchors(), zwischengespeichert
};

/// Audio quantisieren: setzt auf jeden Einschwinger einen Marker und zieht ihn zur nächsten
/// Rasterlinie.
///
/// onsets: Zeiten der Einschwinger in der Aufnahme. grid: Abstand der Rasterlinien in Sekunden
/// (z. B. eine Sechzehntel), gridOffset: Lage der ersten Linie. strength 0 bis 1: 1 setzt genau
/// aufs Raster, 0,5 den halben Weg (lässt etwas vom Spielgefühl). Einschwinger, die weiter als
/// maxMoveSeconds von ihrer Linie liegen, bleiben, wo sie sind (sie waren wohl so gemeint).
/// Marker, die ihre Nachbarn überholen oder zu stark strecken würden, werden ausgelassen.
[[nodiscard]] std::vector<WarpMarker> quantizeOnsets (std::span<const double> onsets,
                                                      double sourceLengthSeconds,
                                                      double grid,
                                                      double gridOffset = 0.0,
                                                      float strength = 1.0f,
                                                      double maxMoveSeconds = 0.25);

} // namespace fk::dsp::warp
