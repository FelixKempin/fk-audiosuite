#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace fk::dsp::nonlinear
{

/// Oversampling für nichtlineare Stufen (Clipper, Röhre, Sättigung), ein Kanal.
///
/// Eine Kennlinie erzeugt Obertöne. Liegen sie über der halben Abtastrate, spiegeln sie als
/// unharmonische Töne in den Hörbereich zurück (Aliasing). Abhilfe: das Signal auf die 2-, 4-
/// oder 8-fache Rate bringen, dort verzerren, die Obertöne über 20 kHz wegfiltern und zurück.
///
/// Aufbau: Kaskade von Halbband-Filtern (jede Stufe verdoppelt die Rate). Ein Halbband-Filter
/// ist ein FIR-Tiefpass bei einem Viertel der Abtastrate, bei dem jeder zweite Koeffizient null
/// ist: halbe Rechenarbeit. Die erste Stufe ist steil (71 Koeffizienten), die folgenden dürfen
/// flacher sein (23 und 15), weil dort zwischen Nutzsignal und Spiegelbild viel Platz liegt.
/// Linearphasig; die Laufzeit ist eine ganze Zahl von Samples (getLatencySamples) und wird dem
/// Host gemeldet.
///
/// Gebrauch je Block: upsample() liefert den Puffer in der hohen Rate, dort bearbeiten,
/// dann downsample().
///
/// Echtzeit: prepare() allokiert, alles andere nicht. Blöcke dürfen höchstens so lang sein wie
/// maxBlockSize aus prepare().
class HalfbandOversampler final
{
public:
    /// factor: 1 (aus), 2, 4 oder 8.
    void prepare (int factor, std::size_t maxBlockSize);
    void reset() noexcept;

    /// Bringt input auf die hohe Rate. Der zurückgegebene Puffer (input.size() * factor Samples)
    /// gehört dem HalfbandOversampler und gilt bis zum nächsten Aufruf.
    [[nodiscard]] std::span<float> upsample (std::span<const float> input) noexcept;

    /// Filtert den zuletzt von upsample() gelieferten Puffer und schreibt ihn in der Grundrate
    /// nach output (gleiche Länge wie der Eingang von upsample()).
    void downsample (std::span<float> output) noexcept;

    [[nodiscard]] int getFactor() const noexcept { return factor; }

    /// Laufzeit von upsample() plus downsample() in Samples der Grundrate.
    [[nodiscard]] std::size_t getLatencySamples() const noexcept { return latencySamples; }

private:
    /// Eine Verdopplungsstufe: Filter für hinauf und herunter mit eigenem Zustand.
    struct Stage
    {
        void prepare (std::size_t quarterLength, std::size_t padSamples);
        void reset() noexcept;
        void up (std::span<const float> input, std::span<float> output) noexcept;
        void down (std::span<const float> input, std::span<float> output) noexcept;

        std::vector<float> taps;      ///< die von null verschiedenen Koeffizienten (ohne den mittleren), Summe 1
        std::size_t centreDelay = 0;  ///< Verzögerung des mittleren Koeffizienten in Samples der niedrigen Rate
        std::vector<float> upHistory; ///< Ringpuffer der Eingänge (hinauf)
        std::vector<float> downEven;  ///< Ringpuffer der geraden Samples (herunter)
        std::vector<float> downOdd;   ///< Ringpuffer der ungeraden Samples (herunter)
        std::vector<float> pad;       ///< Ausgleichsverzögerung, damit die Laufzeit in der Grundrate ganzzahlig ist
        std::size_t upIndex = 0;
        std::size_t downIndex = 0;
        std::size_t padIndex = 0;
    };

    std::vector<Stage> stages;
    std::vector<std::vector<float>> buffers; ///< je Stufe der Puffer in ihrer hohen Rate
    std::size_t currentSize = 0;             ///< Länge des letzten Eingangs von upsample()
    std::size_t latencySamples = 0;
    int factor = 1;
};

} // namespace fk::dsp::nonlinear
