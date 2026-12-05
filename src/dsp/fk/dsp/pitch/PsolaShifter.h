#pragma once

#include "fk/dsp/pitch/NoteCorrection.h"
#include "fk/dsp/pitch/PitchCurve.h"

#include <cstddef>
#include <span>
#include <vector>

namespace fk::dsp::pitch
{

/// Ändert die Tonhöhe einer einstimmigen Aufnahme entlang einer Korrekturkurve, ohne die Länge
/// und ohne die Klangfarbe zu ändern (TD-PSOLA: Pitch Synchronous Overlap and Add). Offline.
///
/// Eine Stimme ist eine Folge von Stößen der Stimmlippen; jeder Stoß regt den Mundraum an, der
/// ihm seine Klangfarbe gibt (die Formanten). Die Tonhöhe ist der Abstand der Stöße, die
/// Klangfarbe steckt in der Form jedes einzelnen. Das Verfahren:
/// 1. Die Stöße finden (Pitch-Marken): mit der bekannten Periode von Marke zu Marke, jeweils auf
///    die Spitze der Welle gesetzt. In Abschnitten ohne Ton stehen die Marken in festem Abstand.
/// 2. Um jede Marke ein Stück von zwei Perioden Länge mit weichem Fenster ausschneiden.
/// 3. Die Stücke mit neuem Abstand wieder zusammensetzen: enger = höher, weiter = tiefer. Weil
///    jedes Stück seine Form behält, bleibt die Klangfarbe; weil Stücke wiederholt oder
///    ausgelassen werden, bleibt die Länge.
/// Formanten verschieben: Jedes Stück wird beim Einsetzen gestaucht oder gedehnt.
/// Abschnitte ohne Ton (Konsonanten, Atmer, Pausen) werden unverändert übernommen.
/// Bei pitchRatio 1 und formantRatio 1 kommt das Original heraus.
///
/// Mehrere Kanäle teilen sich die Marken (aus der Mono-Summe), damit das Stereobild steht.
/// Nicht für den Audio-Thread: allokiert.
struct PsolaResult
{
    std::vector<std::vector<float>> channels; ///< so lang wie der Eingang
    std::vector<std::size_t> marks;           ///< die gefundenen Pitch-Marken (für Tests und Anzeige)
};

[[nodiscard]] PsolaResult psolaShift (std::span<const std::span<const float>> channels,
                                      double sampleRate,
                                      const PitchCurve& curve,
                                      const CorrectionCurve& correction);

} // namespace fk::dsp::pitch
