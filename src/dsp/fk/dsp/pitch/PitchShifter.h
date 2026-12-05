#pragma once

#include "fk/dsp/analysis/PitchTracker.h"
#include "fk/dsp/delay/FractionalDelayLine.h"

#include <array>
#include <span>

namespace fk::dsp::pitch
{

/// Tonhöhe in Echtzeit verschieben, stereo, ohne Latenz: für Oktaver, Dopplungen, Harmonien.
///
/// Prinzip (wie ein drehender Tonkopf an einer Bandschleife): Zwei Leseköpfe lesen aus einer
/// Verzögerungsleitung und wandern dabei stetig, schneller oder langsamer als das Band. Dadurch
/// kommt das Material höher oder tiefer heraus. Ist ein Kopf am Ende seines Wegs, springt er
/// zurück; damit man den Sprung nicht hört, ist er genau dann stumm (Dreiecksfenster) und der
/// andere, um einen halben Weg versetzte Kopf voll da.
/// Grain bestimmt die Länge des Wegs: lang klingt glatter, verschmiert aber Anschläge; kurz hält
/// Anschläge, klingt aber rauer.
///
/// Sprung ohne Bruch: Beim Zurückspringen landet der Kopf an einer anderen Stelle der Welle. Passt
/// die Weglänge nicht zur Periode des Tons, stoßen die Stücke phasenverschoben aneinander und der
/// Ton schwebt und liegt daneben. Deshalb läuft ein Tonhöhenerkenner mit: Liegt ein klarer Ton an,
/// wird die Weglänge auf ein ganzes Vielfaches seiner Periode gezogen. Einstimmiges Material
/// (Stimme, Bass, Sologitarre) kommt so sauber heraus; bei Akkorden und Geräusch gilt die
/// eingestellte Länge, dort bleibt ein leichtes Schweben.
///
/// Echtzeit: prepare() allokiert, process() nicht.
class PitchShifter final
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    void setSemitones (float semitones) noexcept; ///< −24 bis +24, auch gebrochen
    void setGrainMs (float grainMs) noexcept;     ///< 20 bis 120
    void setFeedback (float feedback) noexcept;   ///< 0 bis 0,9: jede Wiederholung noch einmal verschoben
    void setMix (float newMix) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

private:
    static constexpr double maxGrainMs = 120.0;

    double sampleRate = 48000.0;
    std::array<delay::FractionalDelayLine, 2> lines;
    std::array<float, 2> lastWet {};
    double phase = 0.0; ///< Stellung der Köpfe auf ihrem Weg, 0 bis 1
    float ratio = 1.0f;
    analysis::PitchTracker tracker;
    std::array<float, 64> mono {};
    float nominalGrainSamples = 2880.0f; ///< eingestellte Weglänge
    float grainSamples = 2880.0f;        ///< wirksame Weglänge, gleitet zum Vielfachen der Periode
    float grainSlew = 0.0f;
    float feedback = 0.0f;
    float mix = 1.0f;
};

} // namespace fk::dsp::pitch
