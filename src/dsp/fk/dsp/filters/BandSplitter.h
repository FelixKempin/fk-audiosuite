#pragma once

#include "fk/dsp/filters/Biquad.h"

#include <array>
#include <cstddef>
#include <span>

namespace fk::dsp::filters
{

/// Frequenzweiche: teilt ein Signal in zwei bis vier Bänder, die sich wieder zum Original
/// zusammensetzen (bis auf die Phase). Ein Kanal; für Stereo zwei Instanzen.
///
/// Jede Trennstelle ist eine Linkwitz-Riley-Weiche vierter Ordnung: zwei Butterworth-Filter
/// zweiter Ordnung hintereinander, einmal als Tiefpass, einmal als Hochpass. Beide Zweige
/// liegen an der Trennfrequenz bei −6 dB und sind dort in Phase, deshalb ist ihre Summe im
/// Betrag überall 1 (ein Allpass) und hat keinen Buckel.
///
/// Mehrere Bänder: Das Signal wird von unten nach oben geteilt (Band 1 | Rest, Rest in
/// Band 2 | Rest ...). Ein tieferes Band hat die Phasendrehung der höheren Trennstellen nicht
/// mitbekommen; damit die Summe trotzdem stimmt, läuft es durch je einen Allpass mit derselben
/// Phase.
///
/// Echtzeit: processSample() allokiert nicht. setCrossovers() rechnet Koeffizienten: pro Block
/// oder bei Parameterwechsel, nicht pro Sample.
class BandSplitter final
{
public:
    static constexpr std::size_t maxBands = 4;
    using Bands = std::array<float, maxBands>;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /// Trennfrequenzen in Hz, aufsteigend, eine bis drei: das ergibt zwei bis vier Bänder.
    /// Jede wird auf [20 Hz, 0,45 * Samplerate] begrenzt und über der vorigen gehalten.
    void setCrossovers (std::span<const float> frequenciesHz) noexcept;

    [[nodiscard]] std::size_t getBandCount() const noexcept { return bandCount; }

    /// Teilt ein Sample; Band 0 ist das tiefste. Einträge ab getBandCount() sind 0.
    [[nodiscard]] Bands processSample (float input) noexcept;

private:
    using Filter = Biquad<float>;

    struct Crossover
    {
        std::array<Filter, 2> lowPass;
        std::array<Filter, 2> highPass;
    };

    std::array<Crossover, maxBands - 1> crossovers;
    /// compensation[band][n]: Allpass für die n-te Trennstelle oberhalb der eigenen des Bandes.
    std::array<std::array<Filter, maxBands - 2>, maxBands - 2> compensation;
    double currentSampleRate = 48000.0;
    std::size_t bandCount = 2;
};

} // namespace fk::dsp::filters
