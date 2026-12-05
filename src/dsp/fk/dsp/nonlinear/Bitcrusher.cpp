#include "fk/dsp/nonlinear/Bitcrusher.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::nonlinear
{

void Bitcrusher::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    reset();
}

void Bitcrusher::reset() noexcept
{
    phase = 1.0;
    held = {};
}

void Bitcrusher::setBits (float bits) noexcept
{
    // Bereich −1 bis +1 in 2^bits Stufen. Ab 24 Bit ist die Stufe kleiner als float auflöst.
    step = bits >= 24.0f ? 0.0f : 2.0f / std::pow (2.0f, std::clamp (bits, 1.0f, 24.0f));
}

void Bitcrusher::setRateHz (float rateHz) noexcept
{
    increment = std::clamp (static_cast<double> (rateHz) / sampleRate, 0.0005, 1.0);
}

void Bitcrusher::setMix (float newMix) noexcept
{
    mix = std::clamp (newMix, 0.0f, 1.0f);
}

void Bitcrusher::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());

    for (std::size_t n = 0; n < count; ++n)
    {
        phase += increment;

        // Zeit für einen neuen Wert: abtasten und auf die Stufen runden. Sonst den alten halten.
        if (phase >= 1.0)
        {
            phase -= 1.0;
            held[0] = step > 0.0f ? std::round (left[n] / step) * step : left[n];
            held[1] = step > 0.0f ? std::round (right[n] / step) * step : right[n];
        }

        left[n] = left[n] * (1.0f - mix) + held[0] * mix;
        right[n] = right[n] * (1.0f - mix) + held[1] * mix;
    }
}

} // namespace fk::dsp::nonlinear
