#pragma once

#include "fk/dsp/dynamics/EnvelopeFollower.h"

#include <span>

namespace fk::dsp::dynamics
{

/// Expander (abwärts), stereo gekoppelt: macht Leises leiser, das Gegenstück zum Kompressor.
///
/// Unter dem Threshold wird jedes dB, das der Pegel fällt, zu Ratio dB: Ratio 2 halbiert leise
/// Stellen in dB gerechnet. Anders als ein Gate schaltet er nicht hart zu, sondern drückt
/// Rauschen, Übersprechen und Raum zwischen den Tönen sanft weg. Range begrenzt die Absenkung.
/// Mit hohem Ratio und großem Range verhält er sich wie ein Gate.
///
/// Sidechain: Der Pegel kann an einem anderen Signal gemessen werden.
/// Echtzeit: allokiert nie.
class Expander final
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void setThresholdDb (float thresholdDb) noexcept;
    void setRatio (float ratio) noexcept;          ///< 1 (aus) bis 10
    void setRangeDb (float rangeDb) noexcept;      ///< größte Absenkung, positiv
    void setAttackMs (double attackMs) noexcept;   ///< wie schnell er öffnet
    void setReleaseMs (double releaseMs) noexcept; ///< wie schnell er absenkt

    void process (std::span<float> left, std::span<float> right) noexcept;
    void process (std::span<float> left,
                  std::span<float> right,
                  std::span<const float> detectLeft,
                  std::span<const float> detectRight) noexcept;

    /// Aktuelle Absenkung in dB (≤ 0).
    [[nodiscard]] float getCurrentGainReductionDb() const noexcept;

    /// Statische Kennlinie: Absenkung in dB (≤ 0) zum Eingangspegel.
    [[nodiscard]] float computeGainReductionDb (float inputLevelDb) const noexcept;

private:
    EnvelopeFollower envelope; ///< läuft auf der Absenkung: Attack der Hüllkurve = Absenken
    float thresholdDb = -40.0f;
    float ratio = 2.0f;
    float rangeDb = 40.0f;
    float currentReductionDb = 0.0f;
};

} // namespace fk::dsp::dynamics
