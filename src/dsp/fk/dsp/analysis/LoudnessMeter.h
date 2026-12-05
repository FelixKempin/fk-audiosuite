#pragma once

#include "fk/dsp/analysis/TruePeakMeter.h"
#include "fk/dsp/filters/Biquad.h"

#include <array>
#include <cstddef>
#include <span>

namespace fk::dsp::analysis
{

/// Lautheit nach ITU-R BS.1770 / EBU R 128 für Stereo: Momentary, Short-Term, Integrated (LUFS)
/// und der wahre Spitzenwert (dBTP).
///
/// Lautheit ist nicht Pegel: Das Ohr hört Höhen lauter als Bässe. Deshalb läuft das Signal erst
/// durch die K-Bewertung (Höhen ab 1,7 kHz um 4 dB angehoben, Bässe unter 38 Hz weggefiltert),
/// dann wird die mittlere Leistung gemessen.
/// - Momentary: die letzten 400 ms.
/// - Short-Term: die letzten 3 s.
/// - Integrated: über die ganze Messung, mit Gating: Blöcke unter −70 LUFS (Stille) zählen nicht,
///   danach auch keine, die mehr als 10 LU unter dem Mittel der übrigen liegen (leise Pausen
///   ziehen den Wert nicht herunter). Das ist die Zahl, nach der Streaming-Dienste normalisieren.
///
/// Für Integrated werden die 400-ms-Blöcke in ein Histogramm (0,1-LU-Schritte) gezählt statt
/// gespeichert: fester Speicher, beliebig lange Messung.
///
/// Echtzeit: allokiert nie.
class LoudnessMeter final
{
public:
    static constexpr float silenceLufs = -100.0f;

    void prepare (double sampleRate) noexcept;

    /// Beginnt eine neue Messung (Integrated und True Peak von vorn).
    void reset() noexcept;

    void process (std::span<const float> left, std::span<const float> right) noexcept;

    [[nodiscard]] float getMomentaryLufs() const noexcept;
    [[nodiscard]] float getShortTermLufs() const noexcept;
    [[nodiscard]] float getIntegratedLufs() const noexcept;

    /// Größter wahrer Spitzenwert seit reset() in dBTP.
    [[nodiscard]] float getTruePeakDb() const noexcept;

private:
    static constexpr std::size_t momentaryBlocks = 4;  ///< 4 × 100 ms
    static constexpr std::size_t shortTermBlocks = 30; ///< 30 × 100 ms
    static constexpr std::size_t histogramBins = 800;  ///< −70 bis +10 LUFS in 0,1 LU
    using Filter = filters::Biquad<double>;

    void finishBlock() noexcept;
    [[nodiscard]] float loudnessOfLast (std::size_t blocks) const noexcept;

    std::array<Filter, 2> shelf;
    std::array<Filter, 2> highPass;
    std::array<TruePeakMeter, 2> truePeak;
    std::size_t blockLength = 4800;
    std::size_t blockFill = 0;
    double blockSum = 0.0;
    std::array<double, shortTermBlocks> blockPowers {}; ///< Ring der letzten 100-ms-Leistungen
    std::size_t blockIndex = 0;
    std::size_t blocksSeen = 0;
    std::array<double, histogramBins> histogramPower {};
    std::array<std::size_t, histogramBins> histogramCount {};
    float maxTruePeak = 0.0f;
};

} // namespace fk::dsp::analysis
