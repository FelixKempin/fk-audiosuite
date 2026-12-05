#include "fk/dsp/modulation/Chorus.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::modulation
{

void Chorus::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    lfo.prepare (sampleRate);

    for (auto& line : lines)
        line.prepare (static_cast<std::size_t> (maxDelayMs * 2.0 * 0.001 * sampleRate) + 8);

    smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.05 * sampleRate)));
    setSettings (current);
    smoothedDelaySamples = current.delayMs * 0.001f * static_cast<float> (sampleRate);
    reset();
}

void Chorus::reset() noexcept
{
    lfo.reset();

    for (auto& line : lines)
        line.reset();

    lastWet = {};
}

void Chorus::setSettings (const Settings& settings) noexcept
{
    current = settings;
    current.delayMs = std::clamp (current.delayMs, 0.1f, static_cast<float> (maxDelayMs));
    current.depth = std::clamp (current.depth, 0.0f, 1.0f);
    current.feedback = std::clamp (current.feedback, -0.95f, 0.95f);
    current.mix = std::clamp (current.mix, 0.0f, 1.0f);
    current.voices = std::clamp (current.voices, 1, 3);
    lfo.setRateHz (static_cast<double> (current.rateHz));
}

void Chorus::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());
    const float targetDelay = current.delayMs * 0.001f * static_cast<float> (sampleRate);
    const float voiceGain = 1.0f / static_cast<float> (current.voices);
    const std::array<std::span<float>, 2> signals { left, right };

    for (std::size_t n = 0; n < count; ++n)
    {
        smoothedDelaySamples += smoothing * (targetDelay - smoothedDelaySamples);
        const float swing = smoothedDelaySamples * current.depth;

        for (std::size_t c = 0; c < 2; ++c)
        {
            const float dry = signals[c][n];
            float wet = 0.0f;

            // Die Stimmen schwanken um je eine Drittelperiode versetzt, der rechte Kanal zusätzlich.
            for (int voice = 0; voice < current.voices; ++voice)
            {
                const double offset =
                    static_cast<double> (voice) / 3.0 + (c == 1 ? static_cast<double> (current.stereoPhase) : 0.0);
                const float delaySamples = smoothedDelaySamples + swing * lfo.read (Lfo::Shape::sine, offset);
                wet += lines[c].read (std::max (delay::FractionalDelayLine::minimumDelay, delaySamples));
            }

            wet *= voiceGain;
            lines[c].push (dry + current.feedback * lastWet[c]);
            lastWet[c] = wet;
            signals[c][n] = dry * (1.0f - current.mix) + wet * current.mix;
        }

        lfo.advance();
    }
}

} // namespace fk::dsp::modulation
