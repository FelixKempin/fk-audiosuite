#include "fk/dsp/nonlinear/Clipper.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::nonlinear
{

void Clipper::setCeilingDb (float ceilingDb) noexcept
{
    ceiling = std::pow (10.0f, ceilingDb / 20.0f);
}

void Clipper::setSoftness (float softness) noexcept
{
    knee = 1.0f - std::clamp (softness, 0.0f, 1.0f);
}

float Clipper::processSample (float input) const noexcept
{
    const float level = std::abs (input) / ceiling;

    if (level <= knee)
        return input;

    const float room = 1.0f - knee;
    const float shaped = room > 0.0f ? knee + room * std::tanh ((level - knee) / room) : 1.0f;
    return std::copysign (shaped * ceiling, input);
}

void Clipper::process (std::span<float> buffer) const noexcept
{
    for (float& sample : buffer)
        sample = processSample (sample);
}

} // namespace fk::dsp::nonlinear
