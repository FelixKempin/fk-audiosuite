#pragma once

#include <array>
#include <span>

namespace fk::dsp::nonlinear
{

/// Bitcrusher, stereo: macht das Signal absichtlich grob, wie alte Sampler und Spielkonsolen.
///
/// Zwei Wege: weniger Bits (die Werte rasten auf wenige Stufen ein: Rauschen und Knirschen, das
/// mit dem Signal mitgeht) und eine niedrigere Abtastrate (jeder Wert wird mehrere Samples lang
/// gehalten: metallische Spiegeltöne, weil bewusst kein Filter davor sitzt).
///
/// Echtzeit: allokiert nie.
class Bitcrusher final
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void setBits (float bits) noexcept;     ///< 1 bis 24 (24 = praktisch unverändert)
    void setRateHz (float rateHz) noexcept; ///< Ziel-Abtastrate; ab der echten Abtastrate aus
    void setMix (float newMix) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

private:
    double sampleRate = 48000.0;
    float step = 0.0f;      ///< Stufenhöhe; 0 = keine Quantisierung
    double increment = 1.0; ///< Anteil eines neuen Werts je Sample (1 = jedes Sample neu)
    double phase = 1.0;
    float mix = 1.0f;
    std::array<float, 2> held {};
};

} // namespace fk::dsp::nonlinear
