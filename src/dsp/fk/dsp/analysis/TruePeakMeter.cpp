#include "fk/dsp/analysis/TruePeakMeter.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::analysis
{

TruePeakMeter::TruePeakMeter() noexcept
{
    // Gefensterter Sinc (Hann) mit Grenzfrequenz bei der halben Grundrate, in vier Teilfilter
    // zerlegt: Teilfilter p liefert den Wert p/4 Sample hinter der Stützstelle.
    constexpr std::size_t length = phases * tapsPerPhase;
    const double centre = static_cast<double> (length) * 0.5;

    for (std::size_t phase = 0; phase < phases; ++phase)
    {
        double sum = 0.0;
        std::array<double, tapsPerPhase> taps {};

        for (std::size_t tap = 0; tap < tapsPerPhase; ++tap)
        {
            const double position = static_cast<double> (tap * phases + phase) - centre;
            const double x = std::numbers::pi * position / static_cast<double> (phases);
            const double sinc = std::abs (x) < 1e-12 ? 1.0 : std::sin (x) / x;
            const double window = 0.5 + 0.5 * std::cos (std::numbers::pi * position / centre);
            taps[tap] = sinc * window;
            sum += taps[tap];
        }

        // Jedes Teilfilter auf Summe 1: Gleichspannung und tiefe Töne kommen mit ihrem Pegel heraus.
        for (std::size_t tap = 0; tap < tapsPerPhase; ++tap)
            coefficients[phase][tap] = static_cast<float> (taps[tap] / sum);
    }
}

void TruePeakMeter::reset() noexcept
{
    history.fill (0.0f);
    writeIndex = 0;
}

float TruePeakMeter::processSample (float input) noexcept
{
    history[writeIndex] = input;
    float peak = 0.0f;

    for (const auto& phase : coefficients)
    {
        float value = 0.0f;
        std::size_t read = writeIndex;

        // Der jüngste Eingang gehört zum ersten Koeffizienten (Faltung).
        for (std::size_t tap = 0; tap < tapsPerPhase; ++tap)
        {
            value += phase[tap] * history[read];
            read = read == 0 ? tapsPerPhase - 1 : read - 1;
        }

        peak = std::max (peak, std::abs (value));
    }

    writeIndex = writeIndex + 1 == tapsPerPhase ? 0 : writeIndex + 1;
    return peak;
}

float TruePeakMeter::process (std::span<const float> buffer) noexcept
{
    float peak = 0.0f;

    for (const float sample : buffer)
        peak = std::max (peak, processSample (sample));

    return peak;
}

} // namespace fk::dsp::analysis
