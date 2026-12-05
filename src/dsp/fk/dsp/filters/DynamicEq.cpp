#include "fk/dsp/filters/DynamicEq.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::filters
{

namespace
{
constexpr int updateInterval = 16;
constexpr float fullRangeDb = 12.0f; ///< so weit über dem Threshold wirkt die ganze Range
constexpr float floorLevel = 1e-6f;
} // namespace

void DynamicEq::prepare (double sampleRate) noexcept
{
    currentSampleRate = sampleRate;
    attack = static_cast<float> (1.0 - std::exp (-1.0 / (0.005 * sampleRate)));
    release = static_cast<float> (1.0 - std::exp (-1.0 / (0.120 * sampleRate)));

    for (State& state : states)
        updateDetector (state);

    reset();
}

void DynamicEq::reset() noexcept
{
    for (State& state : states)
    {
        for (Filter& filter : state.detectors)
            filter.reset();

        for (Filter& filter : state.filters)
            filter.reset();

        state.envelope = 0.0f;
        state.dynamicDb = 0.0f;
        state.appliedDb = 1000.0f;
    }

    untilUpdate = 0;
}

void DynamicEq::updateDetector (State& state) noexcept
{
    const double frequency = std::clamp (static_cast<double> (state.band.frequencyHz), 20.0, currentSampleRate * 0.45);
    const auto coefficients = Filter::makeCoefficients (
        FilterType::bandPass, currentSampleRate, frequency, std::max (0.1, static_cast<double> (state.band.q)));

    for (Filter& filter : state.detectors)
        filter.setCoefficients (coefficients);
}

void DynamicEq::setBand (std::size_t index, const Band& band) noexcept
{
    State& state = states[std::min (index, numBands - 1)];

    if (band == state.band)
        return;

    state.band = band;
    state.appliedDb = 1000.0f; // Koeffizienten beim nächsten Durchgang neu rechnen
    updateDetector (state);
}

void DynamicEq::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());

    for (std::size_t n = 0; n < count; ++n)
    {
        const bool update = untilUpdate <= 0;

        if (update)
            untilUpdate = updateInterval;

        --untilUpdate;

        for (State& state : states)
        {
            if (! state.band.enabled)
                continue;

            // Pegel im Band messen (vor der Bearbeitung dieses Bandes).
            const float level = std::max (std::abs (state.detectors[0].processSample (left[n])),
                                          std::abs (state.detectors[1].processSample (right[n])));
            state.envelope += (level > state.envelope ? attack : release) * (level - state.envelope);

            if (update)
            {
                const float over = 20.0f * std::log10 (std::max (state.envelope, floorLevel)) - state.band.thresholdDb;
                state.dynamicDb = state.band.rangeDb * std::clamp (over / fullRangeDb, 0.0f, 1.0f);
                const float totalDb = state.band.gainDb + state.dynamicDb;

                if (std::abs (totalDb - state.appliedDb) > 0.02f)
                {
                    state.appliedDb = totalDb;
                    const double frequency =
                        std::clamp (static_cast<double> (state.band.frequencyHz), 20.0, currentSampleRate * 0.45);
                    const auto coefficients =
                        Filter::makeCoefficients (FilterType::peak,
                                                  currentSampleRate,
                                                  frequency,
                                                  std::max (0.1, static_cast<double> (state.band.q)),
                                                  static_cast<double> (totalDb));

                    for (Filter& filter : state.filters)
                        filter.setCoefficients (coefficients);
                }
            }

            left[n] = state.filters[0].processSample (left[n]);
            right[n] = state.filters[1].processSample (right[n]);
        }
    }
}

float DynamicEq::getDynamicGainDb (std::size_t index) const noexcept
{
    return states[std::min (index, numBands - 1)].dynamicDb;
}

} // namespace fk::dsp::filters
