#include "fk/dsp/analysis/PitchEstimate.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::analysis
{

namespace
{
constexpr float peakPickRatio = 0.9f; ///< das erste Maximum, das 90 % des höchsten erreicht
constexpr float silenceLevel = 1e-4f;
} // namespace

PitchEstimate estimatePitch (std::span<const float> window,
                             double sampleRate,
                             double minHz,
                             double maxHz,
                             std::span<float> scratch,
                             float clarityThreshold) noexcept
{
    const std::size_t size = window.size();
    const std::size_t minLag = std::max<std::size_t> (2, static_cast<std::size_t> (sampleRate / maxHz));
    const std::size_t maxLag = std::min (
        { size / 2, static_cast<std::size_t> (sampleRate / minHz) + 2, scratch.size() > 1 ? scratch.size() - 2 : 0 });

    if (maxLag <= minLag + 1)
        return {};

    float peak = 0.0f;

    for (const float sample : window)
        peak = std::max (peak, std::abs (sample));

    if (peak < silenceLevel)
        return {};

    // NSDF(τ) = 2·Σ x[i]·x[i+τ] / Σ (x[i]² + x[i+τ]²): +1 bei perfekter Wiederholung.
    for (std::size_t lag = 0; lag <= maxLag + 1; ++lag)
    {
        float correlation = 0.0f;
        float energy = 0.0f;

        for (std::size_t i = 0; i + lag < size; ++i)
        {
            correlation += window[i] * window[i + lag];
            energy += window[i] * window[i] + window[i + lag] * window[i + lag];
        }

        scratch[lag] = energy > 0.0f ? 2.0f * correlation / energy : 0.0f;
    }

    // Erst hinter dem ersten Nulldurchgang suchen (τ = 0 ist immer +1), dann alle Maxima ansehen:
    // gewählt wird das erste, das nahe an das höchste herankommt (sonst gewinnt eine Oktave tiefer).
    std::size_t start = 1;

    while (start < maxLag && scratch[start] > 0.0f)
        ++start;

    const std::size_t first = std::max (start, minLag);
    float highest = 0.0f;

    for (std::size_t lag = first; lag <= maxLag; ++lag)
        if (scratch[lag] > scratch[lag - 1] && scratch[lag] >= scratch[lag + 1])
            highest = std::max (highest, scratch[lag]);

    if (highest < clarityThreshold)
        return { 0.0f, highest };

    for (std::size_t lag = first; lag <= maxLag; ++lag)
    {
        if (scratch[lag] > scratch[lag - 1] && scratch[lag] >= scratch[lag + 1] &&
            scratch[lag] >= peakPickRatio * highest)
        {
            // Parabel durch das Maximum und seine Nachbarn: die Periode zwischen den Samples.
            const float before = scratch[lag - 1];
            const float centre = scratch[lag];
            const float after = scratch[lag + 1];
            const float denominator = before - 2.0f * centre + after;
            const float offset = denominator < 0.0f ? 0.5f * (before - after) / denominator : 0.0f;
            return { static_cast<float> (sampleRate / (static_cast<double> (lag) + static_cast<double> (offset))),
                     centre };
        }
    }

    return { 0.0f, highest };
}

} // namespace fk::dsp::analysis
