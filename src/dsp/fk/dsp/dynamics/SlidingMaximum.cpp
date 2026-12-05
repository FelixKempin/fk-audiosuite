#include "fk/dsp/dynamics/SlidingMaximum.h"

#include <algorithm>
#include <cassert>

namespace fk::dsp::dynamics
{

void SlidingMaximum::prepare (std::size_t windowLength)
{
    assert (windowLength > 0);
    candidates.assign (std::max<std::size_t> (1, windowLength), Candidate {});
    reset();
}

void SlidingMaximum::reset() noexcept
{
    head = 0;
    count = 0;
    position = 0;
}

float SlidingMaximum::push (float value) noexcept
{
    const std::size_t size = candidates.size();

    // Der vorderste ist aus dem Fenster gefallen. Zuerst, damit für den neuen Wert sicher Platz ist.
    if (count > 0 && candidates[head].position + size <= position)
    {
        head = (head + 1) % size;
        --count;
    }

    // Kleinere und gleich große Kandidaten am Ende können nie mehr das Maximum sein.
    while (count > 0 && candidates[(head + count - 1) % size].value <= value)
        --count;

    candidates[(head + count) % size] = { value, position };
    ++count;

    ++position;
    return candidates[head].value;
}

} // namespace fk::dsp::dynamics
