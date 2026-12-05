#pragma once

#include "fk/dsp/dynamics/Compressor.h"
#include "fk/dsp/filters/BandSplitter.h"

#include <array>
#include <span>

namespace fk::dsp::dynamics
{

/// Vier Kompressoren, je einer für ein Frequenzband.
///
/// Ein einzelner Kompressor regelt alles herunter, sobald irgendein Bereich laut ist: Die
/// Bassdrum drückt dann auch den Gesang weg. Hier teilt eine Frequenzweiche das Signal in vier
/// Bänder (filters::BandSplitter), jedes wird für sich komprimiert, danach werden sie wieder
/// summiert. Sind alle Bänder untätig, ist die Summe das Original bis auf die Phase der Weiche.
///
/// Sidechain: Auch das Messsignal wird in dieselben Bänder geteilt; jedes Band hört auf seinen
/// Bereich der anderen Spur.
///
/// Solo: Sobald ein Band auf Solo steht, schweigen die anderen (zum Einstellen der Trennfrequenzen).
/// Echtzeit: allokiert nie.
class MultibandCompressor final
{
public:
    static constexpr std::size_t numBands = 4;

    struct Band
    {
        float thresholdDb = -20.0f;
        float ratio = 3.0f;
        double attackMs = 10.0;
        double releaseMs = 120.0;
        float makeupDb = 0.0f;
        bool solo = false;
        bool bypass = false; ///< Band läuft unkomprimiert durch
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /// Drei Trennfrequenzen in Hz, aufsteigend.
    void setCrossovers (const std::array<float, numBands - 1>& frequenciesHz) noexcept;
    void setBand (std::size_t index, const Band& settings) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;
    void process (std::span<float> left,
                  std::span<float> right,
                  std::span<const float> detectLeft,
                  std::span<const float> detectRight) noexcept;

    /// Absenkung eines Bandes in dB (≤ 0) nach dem letzten process().
    [[nodiscard]] float getBandReductionDb (std::size_t index) const noexcept;

private:
    static constexpr std::size_t chunkSize = 64;

    std::array<filters::BandSplitter, 2> splitters;
    std::array<filters::BandSplitter, 2> detectorSplitters;
    std::array<Compressor, numBands> compressors;
    std::array<Band, numBands> bands;
    std::array<float, numBands - 1> crossovers { 120.0f, 1000.0f, 6000.0f };
};

} // namespace fk::dsp::dynamics
