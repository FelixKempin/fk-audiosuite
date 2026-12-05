#pragma once

#include "fk/dsp/filters/Biquad.h"

#include <array>
#include <cstddef>
#include <span>

namespace fk::dsp::filters
{

/// Grafischer Equalizer, stereo: feste Frequenzen, je Band ein Schieber für den Pegel.
///
/// Zehn Bänder im Oktavabstand (31,5 Hz bis 16 kHz) oder dreißig im Terzabstand (25 Hz bis
/// 20 kHz), die genormten Mittenfrequenzen. Jedes Band ist ein Glockenfilter mit fester Güte,
/// so breit, dass benachbarte Bänder sich gerade überlappen (Oktave: Q 1,41, Terz: Q 4,32).
/// Benachbarte Schieber addieren sich deshalb teilweise, wie bei den Geräten.
///
/// Ein Band bei 0 dB wird übersprungen: Alle Schieber in der Mitte = bitgleich.
/// Echtzeit: allokiert nie; setGainDb() rechnet Koeffizienten nur bei geändertem Wert.
class GraphicEq final
{
public:
    static constexpr std::size_t maxBands = 30;

    /// bandCount: 10 oder 30.
    void prepare (double sampleRate, std::size_t bandCount) noexcept;
    void reset() noexcept;

    void setGainDb (std::size_t band, float gainDb) noexcept;
    void process (std::span<float> left, std::span<float> right) noexcept;

    [[nodiscard]] std::size_t getBandCount() const noexcept { return bandCount; }

    /// Mittenfrequenz eines Bandes in Hz bei bandCount Bändern (10 oder 30).
    [[nodiscard]] static float centreFrequency (std::size_t bandCount, std::size_t band) noexcept;

    /// Frequenzgang in dB zu den eingestellten Pegeln (für Anzeige und Tests).
    [[nodiscard]] double magnitudeDb (double frequencyHz) const noexcept;

private:
    using Filter = Biquad<float>;
    [[nodiscard]] Filter::Coefficients coefficientsFor (std::size_t band) const noexcept;

    double currentSampleRate = 48000.0;
    std::size_t bandCount = 10;
    std::array<float, maxBands> gains {};
    std::array<std::array<Filter, 2>, maxBands> filters;
};

} // namespace fk::dsp::filters
