#include "fk/dsp/pitch/PitchShifter.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::pitch
{

void PitchShifter::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;

    for (auto& line : lines)
        line.prepare (static_cast<std::size_t> (maxGrainMs * 0.001 * sampleRate) + 16);

    tracker.prepare (sampleRate);
    grainSlew = static_cast<float> (1.0 - std::exp (-1.0 / (0.03 * sampleRate)));
    reset();
}

void PitchShifter::reset() noexcept
{
    tracker.reset();
    grainSamples = nominalGrainSamples;
    for (auto& line : lines)
        line.reset();

    lastWet = {};
    phase = 0.0;
}

void PitchShifter::setSemitones (float semitones) noexcept
{
    ratio = std::pow (2.0f, std::clamp (semitones, -24.0f, 24.0f) / 12.0f);
}

void PitchShifter::setGrainMs (float grainMs) noexcept
{
    grainSamples =
        static_cast<float> (std::clamp (static_cast<double> (grainMs), 20.0, maxGrainMs) * 0.001 * sampleRate);
}

void PitchShifter::setFeedback (float newFeedback) noexcept
{
    feedback = std::clamp (newFeedback, 0.0f, 0.9f);
}

void PitchShifter::setMix (float newMix) noexcept
{
    mix = std::clamp (newMix, 0.0f, 1.0f);
}

void PitchShifter::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());
    const std::array<std::span<float>, 2> signals { left, right };
    const float longest = static_cast<float> (maxGrainMs * 0.001 * sampleRate);

    for (std::size_t start = 0; start < count; start += mono.size())
    {
        const std::size_t chunk = std::min (mono.size(), count - start);

        // Tonhöhe des Eingangs verfolgen (Mono-Summe) und die Weglänge auf ein Vielfaches der Periode ziehen.
        for (std::size_t i = 0; i < chunk; ++i)
            mono[i] = 0.5f * (left[start + i] + right[start + i]);

        tracker.process ({ mono.data(), chunk });
        float targetGrain = nominalGrainSamples;

        if (const float frequency = tracker.getFrequencyHz(); frequency > 0.0f)
        {
            const float period = static_cast<float> (sampleRate) / frequency;
            targetGrain = std::min (longest, std::max (1.0f, std::round (nominalGrainSamples / period)) * period);
        }

        for (std::size_t n = start; n < start + chunk; ++n)
        {
            grainSamples += grainSlew * (targetGrain - grainSamples);

            // Die Verzögerung eines Kopfs ändert sich je Sample um (1 − ratio): höher = sie schrumpft,
            // der Kopf holt das Band ein. Ein Weg dauert grainSamples / |1 − ratio| Samples.
            const double step = static_cast<double> (1.0f - ratio) / static_cast<double> (grainSamples);

            for (std::size_t c = 0; c < 2; ++c)
            {
                const float dry = signals[c][n];
                lines[c].push (dry + feedback * lastWet[c]);
                float wet = 0.0f;

                for (const double offset : { 0.0, 0.5 })
                {
                    double position = phase + offset;
                    position -= std::floor (position);
                    // Dreiecksfenster: stumm an den Enden des Wegs, wo der Kopf springt.
                    const float window = static_cast<float> (1.0 - std::abs (2.0 * position - 1.0));
                    const float delaySamples =
                        delay::FractionalDelayLine::minimumDelay + static_cast<float> (position) * grainSamples;
                    wet += window * lines[c].read (delaySamples);
                }

                lastWet[c] = wet;
                signals[c][n] = dry * (1.0f - mix) + wet * mix;
            }

            phase += step;
            phase -= std::floor (phase);
        }
    }
}

} // namespace fk::dsp::pitch
