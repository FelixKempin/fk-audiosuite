#include "fk/dsp/dynamics/DeEsser.h"

#include "fk/dsp/units/Decibels.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::dynamics
{

void DeEsser::prepare (double sampleRate) noexcept
{
    for (auto& splitter : splitters)
        splitter.prepare (sampleRate);

    attack = static_cast<float> (1.0 - std::exp (-1.0 / (0.0005 * sampleRate)));
    release = static_cast<float> (1.0 - std::exp (-1.0 / (0.060 * sampleRate)));
    const float frequency = frequencyHz;
    frequencyHz = -1.0f;
    setFrequencyHz (frequency);
    reset();
}

void DeEsser::reset() noexcept
{
    for (auto& splitter : splitters)
        splitter.reset();

    envelope = 0.0f;
    currentReductionDb = 0.0f;
}

void DeEsser::setFrequencyHz (float newFrequencyHz) noexcept
{
    if (newFrequencyHz == frequencyHz)
        return;

    frequencyHz = newFrequencyHz;
    const std::array<float, 1> crossover { frequencyHz };

    for (auto& splitter : splitters)
        splitter.setCrossovers (crossover);
}

void DeEsser::setThresholdDb (float newThresholdDb) noexcept
{
    thresholdDb = newThresholdDb;
}

void DeEsser::setRangeDb (float newRangeDb) noexcept
{
    rangeDb = std::max (0.0f, newRangeDb);
}

void DeEsser::setListen (bool shouldListen) noexcept
{
    listen = shouldListen;
}

void DeEsser::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());
    float reductionDb = 0.0f;

    for (std::size_t n = 0; n < count; ++n)
    {
        const auto bandsLeft = splitters[0].processSample (left[n]);
        const auto bandsRight = splitters[1].processSample (right[n]);

        const float level = std::max (std::abs (bandsLeft[1]), std::abs (bandsRight[1]));
        envelope += (level > envelope ? attack : release) * (level - envelope);

        // Alles über dem Threshold wird weggenommen, bis zur größten erlaubten Absenkung.
        reductionDb = std::clamp (thresholdDb - units::gainToDecibels (envelope), -rangeDb, 0.0f);
        const float gain = units::decibelsToGain (reductionDb);

        left[n] = (listen ? 0.0f : bandsLeft[0]) + bandsLeft[1] * gain;
        right[n] = (listen ? 0.0f : bandsRight[0]) + bandsRight[1] * gain;
    }

    currentReductionDb = reductionDb;
}

float DeEsser::getCurrentGainReductionDb() const noexcept
{
    return currentReductionDb;
}

} // namespace fk::dsp::dynamics
