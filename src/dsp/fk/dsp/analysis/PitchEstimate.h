#pragma once

#include <span>

namespace fk::dsp::analysis
{

/// Ergebnis einer Tonhöhenschätzung an einem Fenster.
struct PitchEstimate
{
    float frequencyHz = 0.0f; ///< 0, wenn kein klarer Ton erkannt wurde
    float clarity = 0.0f;     ///< wie eindeutig, 0 bis 1 (Höhe des gewählten NSDF-Maximums)
};

/// Schätzt die Tonhöhe eines einstimmigen Signals in einem Fenster (Verfahren nach McLeod).
///
/// Das Signal wird mit sich selbst verglichen, um eine Verschiebung versetzt. Bei der Verschiebung
/// um genau eine Periode passt es wieder am besten zusammen. Die normierte Differenzfunktion (NSDF)
/// misst dieses Zusammenpassen von −1 bis +1; ihr erstes deutliches Maximum ist die Periode.
/// Zwischen den Samples wird mit einer Parabel interpoliert.
///
/// window: die Samples in zeitlicher Reihenfolge. Es sollte mindestens zwei Perioden des tiefsten
/// gesuchten Tons enthalten. scratch: Arbeitsspeicher für die NSDF, mindestens
/// sampleRate / minHz + 3 Werte (der Aufrufer stellt ihn, damit hier nichts allokiert wird).
/// clarityThreshold: Maxima darunter gelten als "kein Ton".
[[nodiscard]] PitchEstimate estimatePitch (std::span<const float> window,
                                           double sampleRate,
                                           double minHz,
                                           double maxHz,
                                           std::span<float> scratch,
                                           float clarityThreshold = 0.8f) noexcept;

} // namespace fk::dsp::analysis
