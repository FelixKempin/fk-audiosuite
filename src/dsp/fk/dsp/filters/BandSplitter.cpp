#include "fk/dsp/filters/BandSplitter.h"

#include <algorithm>
#include <numbers>

namespace fk::dsp::filters
{

namespace
{
constexpr double butterworthQ = 1.0 / std::numbers::sqrt2;
} // namespace

void BandSplitter::prepare (double sampleRate) noexcept
{
    assert (sampleRate > 0.0);
    currentSampleRate = sampleRate;
    const std::array<float, 1> standard { 1000.0f };
    setCrossovers (standard);
    reset();
}

void BandSplitter::reset() noexcept
{
    for (Crossover& crossover : crossovers)
    {
        for (Filter& filter : crossover.lowPass)
            filter.reset();

        for (Filter& filter : crossover.highPass)
            filter.reset();
    }

    for (auto& row : compensation)
        for (Filter& filter : row)
            filter.reset();
}

void BandSplitter::setCrossovers (std::span<const float> frequenciesHz) noexcept
{
    assert (! frequenciesHz.empty() && frequenciesHz.size() < maxBands);
    const std::size_t count = std::clamp<std::size_t> (frequenciesHz.size(), 1, maxBands - 1);
    bandCount = count + 1;
    double previous = 0.0;

    for (std::size_t i = 0; i < count; ++i)
    {
        const double frequency = std::clamp (
            static_cast<double> (frequenciesHz[i]), std::max (20.0, previous * 1.05), currentSampleRate * 0.45);
        previous = frequency;

        const auto lowPass = Filter::makeCoefficients (FilterType::lowPass, currentSampleRate, frequency, butterworthQ);
        const auto highPass =
            Filter::makeCoefficients (FilterType::highPass, currentSampleRate, frequency, butterworthQ);
        const auto allPass = Filter::makeCoefficients (FilterType::allPass, currentSampleRate, frequency, butterworthQ);

        for (Filter& filter : crossovers[i].lowPass)
            filter.setCoefficients (lowPass);

        for (Filter& filter : crossovers[i].highPass)
            filter.setCoefficients (highPass);

        // Jedes Band unterhalb des angrenzenden gleicht diese Trennstelle mit einem Allpass aus.
        for (std::size_t band = 0; band < i; ++band)
            compensation[band][i - band - 1].setCoefficients (allPass);
    }
}

BandSplitter::Bands BandSplitter::processSample (float input) noexcept
{
    Bands bands {};
    float rest = input;

    for (std::size_t i = 0; i + 1 < bandCount; ++i)
    {
        Crossover& crossover = crossovers[i];
        bands[i] = crossover.lowPass[1].processSample (crossover.lowPass[0].processSample (rest));
        rest = crossover.highPass[1].processSample (crossover.highPass[0].processSample (rest));
    }

    bands[bandCount - 1] = rest;

    // Band b wurde an Trennstelle b abgezweigt; die Trennstellen b + 1 ... fehlen ihm als Phase.
    for (std::size_t band = 0; band + 2 < bandCount; ++band)
        for (std::size_t n = 0; band + 1 + n < bandCount - 1; ++n)
            bands[band] = compensation[band][n].processSample (bands[band]);

    return bands;
}

} // namespace fk::dsp::filters
