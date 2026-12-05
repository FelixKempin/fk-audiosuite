#pragma once

#include "fk/dsp/pitch/NoteSegmenter.h"
#include "fk/dsp/pitch/PitchCurve.h"

#include <span>
#include <vector>

namespace fk::dsp::pitch
{

/// Was der Nutzer an einer Note einstellt. Alles 0 = die Note bleibt, wie sie gesungen wurde.
struct NoteEdit
{
    /// Die ganze Note verschieben, in Halbtönen (der Balken wird hoch- oder heruntergezogen).
    float shiftSemitones = 0.0f;

    /// Zur nächsten Halbtonstufe ziehen: 0 = gar nicht, 1 = genau auf den Ton.
    float quantize = 0.0f;

    /// Kurve geradeziehen: 0 = Vibrato und Schwankungen bleiben, 1 = ganz gerader Ton.
    float straighten = 0.0f;

    /// Anfang und Ende der Kurve: Anteil der Note (0 bis 0,5), der vom Geradeziehen ausgenommen
    /// bleibt. Der Einstieg in den Ton (Anschleifen) und der Ausstieg behalten so ihre natürliche
    /// Form; das Geradeziehen blendet über diesen Bereich weich ein und aus.
    float keepStart = 0.0f;
    float keepEnd = 0.0f;

    /// Anfang oder Ende der Kurve anheben oder absenken, in Cent. Der Wert gilt am jeweiligen
    /// Rand und läuft zum anderen Rand gerade auf 0 aus (die Kurve kippt um das andere Ende).
    float tiltStartCents = 0.0f;
    float tiltEndCents = 0.0f;

    /// Glätten: mittelt die Schwankungen der Kurve über dieses Zeitfenster. Schnelles Zittern
    /// verschwindet, die langsame Bewegung (Drift, weites Vibrato) bleibt.
    float smoothMs = 0.0f;

    /// Formanten verschieben, in Halbtönen: ändert die Klangfarbe (größerer oder kleinerer
    /// "Kopf"), nicht die Tonhöhe.
    float formantSemitones = 0.0f;

    /// Lautstärke der Note in dB.
    float gainDb = 0.0f;
};

/// Was der Tonhöhen-Render je Frame braucht.
struct CorrectionCurve
{
    std::vector<float> pitchRatio;   ///< gewünschte Tonhöhe / gesungene Tonhöhe (1 = unverändert)
    std::vector<float> formantRatio; ///< 1 = unverändert
    std::vector<float> gain;         ///< linear
};

/// Rechnet aus Kurve, Noten und Einstellungen die Korrektur je Frame.
///
/// Je Note: Die gesungene Kurve wird in Mittel und Abweichung zerlegt. Die Abweichung wird
/// geglättet (smoothMs), geradegezogen (straighten, ausgenommen Anfang und Ende), das Mittel
/// verschoben (shiftSemitones) und zur Halbtonstufe gezogen (quantize), dazu kommt das Kippen
/// (tilt). An den Notengrenzen würde die Korrektur springen; sie wird deshalb innerhalb eines
/// zusammenhängenden Stücks über transitionSeconds weich überblendet: Der Übergang von einem Ton
/// zum nächsten bleibt ein Gleiten.
/// Frames ohne Note bleiben unverändert. edits ist so lang wie notes.
[[nodiscard]] CorrectionCurve computeCorrection (const PitchCurve& curve,
                                                 std::span<const Note> notes,
                                                 std::span<const NoteEdit> edits,
                                                 double transitionSeconds = 0.03);

/// Die Tonhöhe, die nach der Korrektur herauskommt, in Halbtönen je Frame (0 = kein Ton):
/// für die Anzeige der bearbeiteten Kurve.
[[nodiscard]] std::vector<float> correctedSemitones (const PitchCurve& curve, const CorrectionCurve& correction);

} // namespace fk::dsp::pitch
