#pragma once

#include "fk/dsp/filters/BandSplitter.h"

#include <array>
#include <span>

namespace fk::dsp::dynamics
{

/// De-Esser: nimmt Zischlaute (s, sch, z) aus Gesang, ohne den Rest dumpf zu machen.
///
/// Das Signal wird bei einer Frequenz in unten und oben geteilt (Linkwitz-Riley, die Summe ist
/// wieder das Original). Gemessen wird nur der obere Teil; ist er lauter als der Threshold, wird
/// nur er abgesenkt, höchstens um Range. Ein normaler Kompressor würde bei jedem "s" die ganze
/// Stimme leiser machen.
/// Die Regelung ist schnell (0,5 ms Attack, 60 ms Release), weil Zischlaute kurz sind.
/// Listen gibt nur den oberen Teil aus: zum Einstellen der Frequenz.
///
/// Echtzeit: allokiert nie.
class DeEsser final
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void setFrequencyHz (float frequencyHz) noexcept;
    void setThresholdDb (float thresholdDb) noexcept;
    void setRangeDb (float rangeDb) noexcept; ///< größte Absenkung, positiv
    void setListen (bool shouldListen) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Aktuelle Absenkung des oberen Teils in dB (≤ 0).
    [[nodiscard]] float getCurrentGainReductionDb() const noexcept;

private:
    std::array<filters::BandSplitter, 2> splitters;
    float frequencyHz = 6000.0f;
    float thresholdDb = -30.0f;
    float rangeDb = 12.0f;
    bool listen = false;
    float envelope = 0.0f;
    float attack = 0.0f;
    float release = 0.0f;
    float currentReductionDb = 0.0f;
};

} // namespace fk::dsp::dynamics
