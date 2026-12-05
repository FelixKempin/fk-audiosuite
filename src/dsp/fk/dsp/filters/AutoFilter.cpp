#include "fk/dsp/filters/AutoFilter.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::filters
{

namespace
{
constexpr int updateInterval = 16;
} // namespace

void AutoFilter::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    lfo.prepare (sampleRate);

    for (auto& filter : filters)
        filter.prepare (sampleRate);

    attack = static_cast<float> (1.0 - std::exp (-1.0 / (0.005 * sampleRate)));
    release = static_cast<float> (1.0 - std::exp (-1.0 / (0.15 * sampleRate)));
    setSettings (current);
    reset();
}

void AutoFilter::reset() noexcept
{
    lfo.reset();

    for (auto& filter : filters)
        filter.reset();

    envelope = 0.0f;
    untilUpdate = 0;
}

void AutoFilter::setSettings (const Settings& settings) noexcept
{
    current = settings;
    current.resonance = std::clamp (current.resonance, 0.0f, 0.98f);
    current.mix = std::clamp (current.mix, 0.0f, 1.0f);
    lfo.setRateHz (static_cast<double> (current.lfoRateHz));

    for (auto& filter : filters)
        filter.setMode (current.mode);
}

void AutoFilter::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());
    const std::array<std::span<float>, 2> signals { left, right };

    for (std::size_t n = 0; n < count; ++n)
    {
        const float level = std::max (std::abs (left[n]), std::abs (right[n]));
        envelope += (level > envelope ? attack : release) * (level - envelope);

        if (untilUpdate <= 0)
        {
            untilUpdate = updateInterval;

            for (std::size_t c = 0; c < 2; ++c)
            {
                const float swing =
                    lfo.read (modulation::Lfo::Shape::sine, c == 1 ? static_cast<double> (current.stereoPhase) : 0.0);
                const double octaves = static_cast<double> (current.lfoOctaves * swing +
                                                            current.envelopeOctaves * std::min (1.0f, envelope));
                filters[c].setCutoff (static_cast<double> (current.cutoffHz) * std::pow (2.0, octaves),
                                      current.resonance);
            }
        }

        --untilUpdate;

        for (std::size_t c = 0; c < 2; ++c)
        {
            const float dry = signals[c][n];
            signals[c][n] = dry * (1.0f - current.mix) + filters[c].processSample (dry) * current.mix;
        }

        lfo.advance();
    }
}

} // namespace fk::dsp::filters
