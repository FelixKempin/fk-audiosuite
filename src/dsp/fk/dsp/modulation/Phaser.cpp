#include "fk/dsp/modulation/Phaser.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::modulation
{

namespace
{
constexpr int updateInterval = 16;
constexpr float sweepOctaves = 2.0f;
} // namespace

void Phaser::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    lfo.prepare (sampleRate);
    setSettings (current);
    reset();
}

void Phaser::reset() noexcept
{
    lfo.reset();
    channels = {};
    untilUpdate = 0;
}

void Phaser::setSettings (const Settings& settings) noexcept
{
    current = settings;
    current.stages = std::clamp (current.stages, 2, static_cast<int> (maxStages));
    current.depth = std::clamp (current.depth, 0.0f, 1.0f);
    current.feedback = std::clamp (current.feedback, 0.0f, 0.95f);
    current.mix = std::clamp (current.mix, 0.0f, 1.0f);
    lfo.setRateHz (static_cast<double> (current.rateHz));
}

void Phaser::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());
    const std::array<std::span<float>, 2> signals { left, right };
    const auto stages = static_cast<std::size_t> (current.stages);

    for (std::size_t n = 0; n < count; ++n)
    {
        if (untilUpdate <= 0)
        {
            untilUpdate = updateInterval;

            for (std::size_t c = 0; c < 2; ++c)
            {
                const float lfoValue =
                    lfo.read (Lfo::Shape::sine, c == 1 ? static_cast<double> (current.stereoPhase) : 0.0);
                const double frequency =
                    std::clamp (static_cast<double> (current.centreHz) *
                                    std::pow (2.0, static_cast<double> (sweepOctaves * current.depth * lfoValue)),
                                20.0,
                                sampleRate * 0.45);
                const double tangent = std::tan (std::numbers::pi * frequency / sampleRate);
                channels[c].coefficient = static_cast<float> ((tangent - 1.0) / (tangent + 1.0));
            }
        }

        --untilUpdate;

        for (std::size_t c = 0; c < 2; ++c)
        {
            Channel& channel = channels[c];
            const float dry = signals[c][n];
            float value = dry + current.feedback * channel.last;

            // Allpass erster Ordnung: y = a·x + x[n−1] − a·y[n−1]
            for (std::size_t stage = 0; stage < stages; ++stage)
            {
                const float output =
                    channel.coefficient * value + channel.inputs[stage] - channel.coefficient * channel.outputs[stage];
                channel.inputs[stage] = value;
                channel.outputs[stage] = output;
                value = output;
            }

            channel.last = value;
            signals[c][n] = dry * (1.0f - current.mix) + value * current.mix;
        }

        lfo.advance();
    }
}

} // namespace fk::dsp::modulation
