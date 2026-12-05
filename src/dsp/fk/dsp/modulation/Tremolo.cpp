#include "fk/dsp/modulation/Tremolo.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::modulation
{

void Tremolo::prepare (double sampleRate) noexcept
{
    lfo.prepare (sampleRate);
    smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.002 * sampleRate)));
    setSettings (current);
    reset();
}

void Tremolo::reset() noexcept
{
    lfo.reset();
    gainLeft = 1.0f;
    gainRight = 1.0f;
}

void Tremolo::setSettings (const Settings& settings) noexcept
{
    current = settings;
    current.depth = std::clamp (current.depth, 0.0f, 1.0f);
    lfo.setRateHz (static_cast<double> (current.rateHz));
}

void Tremolo::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());

    for (std::size_t n = 0; n < count; ++n)
    {
        // Schwingung +1 = volle Lautstärke, −1 = um depth abgesenkt.
        const float targetLeft = 1.0f - current.depth * (0.5f - 0.5f * lfo.read (current.shape));
        const float targetRight =
            1.0f - current.depth * (0.5f - 0.5f * lfo.read (current.shape, static_cast<double> (current.stereoPhase)));
        gainLeft += smoothing * (targetLeft - gainLeft);
        gainRight += smoothing * (targetRight - gainRight);
        left[n] *= gainLeft;
        right[n] *= gainRight;
        lfo.advance();
    }
}

} // namespace fk::dsp::modulation
