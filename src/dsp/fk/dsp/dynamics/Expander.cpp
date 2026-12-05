#include "fk/dsp/dynamics/Expander.h"

#include "fk/dsp/units/Decibels.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace fk::dsp::dynamics
{

void Expander::prepare (double sampleRate) noexcept
{
    envelope.prepare (sampleRate);
    reset();
}

void Expander::reset() noexcept
{
    envelope.reset();
    currentReductionDb = 0.0f;
}

void Expander::setThresholdDb (float newThresholdDb) noexcept
{
    thresholdDb = newThresholdDb;
}

void Expander::setRatio (float newRatio) noexcept
{
    ratio = std::clamp (newRatio, 1.0f, 10.0f);
}

void Expander::setRangeDb (float newRangeDb) noexcept
{
    rangeDb = std::max (0.0f, newRangeDb);
}

void Expander::setAttackMs (double attackMs) noexcept
{
    // Öffnen heißt: Die Absenkung geht zurück. Das ist der Abfall der Hüllkurve.
    envelope.setReleaseMs (attackMs);
}

void Expander::setReleaseMs (double releaseMs) noexcept
{
    envelope.setAttackMs (releaseMs);
}

float Expander::computeGainReductionDb (float inputLevelDb) const noexcept
{
    if (inputLevelDb >= thresholdDb)
        return 0.0f;

    return std::max (-rangeDb, (inputLevelDb - thresholdDb) * (ratio - 1.0f));
}

void Expander::process (std::span<float> left, std::span<float> right) noexcept
{
    process (left, right, left, right);
}

void Expander::process (std::span<float> left,
                        std::span<float> right,
                        std::span<const float> detectLeft,
                        std::span<const float> detectRight) noexcept
{
    assert (left.size() == right.size() && detectLeft.size() >= left.size() && detectRight.size() >= left.size());

    for (std::size_t i = 0; i < left.size(); ++i)
    {
        const float level = units::gainToDecibels (std::max (std::abs (detectLeft[i]), std::abs (detectRight[i])));
        const float reduction = envelope.processSample (-computeGainReductionDb (level));
        const float gain = units::decibelsToGain (-reduction);
        left[i] *= gain;
        right[i] *= gain;
    }

    currentReductionDb = -envelope.getCurrentValue();
}

float Expander::getCurrentGainReductionDb() const noexcept
{
    return currentReductionDb;
}

} // namespace fk::dsp::dynamics
