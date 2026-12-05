#pragma once

#include "fk/dsp/analysis/PitchEstimate.h"
#include "fk/dsp/filters/Biquad.h"

#include <cstddef>
#include <span>
#include <vector>

namespace fk::dsp::analysis
{

/// Erkennt die Tonhöhe eines einstimmigen Signals (Stimmgerät), fortlaufend.
///
/// Die Schätzung je Fenster macht estimatePitch() (Verfahren nach McLeod, siehe PitchEstimate.h).
/// Anders als ein Spektrum findet das auch tiefe Töne mit schwachem Grundton (Bass-E).
///
/// Für die Rechenzeit wird das Signal vorher auf die halbe Abtastrate gebracht (Tiefpass, jedes
/// zweite Sample). Bereich: 27 Hz (A0) bis etwa 2 kHz, alle 1024 Eingangssamples ein neuer Wert.
///
/// Echtzeit: prepare() allokiert; process() rechnet pro Analyse rund zwei Millionen
/// Multiplikationen, ohne Allokation.
class PitchTracker final
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    /// Nimmt ein Monosignal auf. Danach liefern die Abfragen den jüngsten Stand.
    void process (std::span<const float> mono) noexcept;

    /// Erkannte Frequenz in Hz; 0, wenn gerade kein klarer Ton anliegt.
    [[nodiscard]] float getFrequencyHz() const noexcept;

    /// Wie eindeutig der Ton ist, 0 bis 1 (ab etwa 0,8 verlässlich).
    [[nodiscard]] float getClarity() const noexcept;

private:
    void analyse() noexcept;

    double decimatedRate = 24000.0;
    filters::Biquad<float> lowPass;
    bool takeSample = true;
    std::vector<float> window;  ///< Ringpuffer der letzten Samples bei halber Rate
    std::vector<float> ordered; ///< dieselben Samples in zeitlicher Reihenfolge, für die Analyse
    std::vector<float> nsdf;
    std::size_t writeIndex = 0;
    std::size_t sinceAnalysis = 0;
    float frequencyHz = 0.0f;
    float clarity = 0.0f;
};

} // namespace fk::dsp::analysis
