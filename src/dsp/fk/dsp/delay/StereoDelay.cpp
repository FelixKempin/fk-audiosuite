#include "fk/dsp/delay/StereoDelay.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::delay
{

void StereoDelay::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    left.prepare (static_cast<std::size_t> (maxDelaySeconds * sampleRate) + 4);
    right.prepare (static_cast<std::size_t> (maxDelaySeconds * sampleRate) + 4);
    lowCutLeft.prepare (sampleRate, filters::OnePole::Mode::highPass, current.lowCutHz);
    lowCutRight.prepare (sampleRate, filters::OnePole::Mode::highPass, current.lowCutHz);
    highCutLeft.prepare (sampleRate, filters::OnePole::Mode::lowPass, current.highCutHz);
    highCutRight.prepare (sampleRate, filters::OnePole::Mode::lowPass, current.highCutHz);
    smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.05 * sampleRate)));
    duckAttack = static_cast<float> (1.0 - std::exp (-1.0 / (0.005 * sampleRate)));
    duckRelease = static_cast<float> (1.0 - std::exp (-1.0 / (0.25 * sampleRate)));
    setSettings (current);
    reset();
}

void StereoDelay::reset() noexcept
{
    snapToTarget = true;
    left.reset();
    right.reset();
    lowCutLeft.reset();
    lowCutRight.reset();
    highCutLeft.reset();
    highCutRight.reset();
    modulationPhase = 0.0;
    duckEnvelope = 0.0f;
}

void StereoDelay::setSettings (const Settings& settings) noexcept
{
    current = settings;
    current.feedback = std::clamp (current.feedback, 0.0f, 0.95f);
    targetDelaySamples = std::clamp (static_cast<float> (static_cast<double> (current.delaySeconds) * sampleRate),
                                     FractionalDelayLine::minimumDelay,
                                     static_cast<float> (maxDelaySeconds * sampleRate));
    lowCutLeft.setCutoff (current.lowCutHz);
    lowCutRight.setCutoff (current.lowCutHz);
    highCutLeft.setCutoff (current.highCutHz);
    highCutRight.setCutoff (current.highCutHz);
}

void StereoDelay::process (std::span<const float> inLeft,
                           std::span<const float> inRight,
                           std::span<float> outLeft,
                           std::span<float> outRight) noexcept
{
    const auto count = std::min ({ inLeft.size(), inRight.size(), outLeft.size(), outRight.size() });

    if (snapToTarget)
    {
        smoothedDelaySamples = targetDelaySamples;
        snapToTarget = false;
    }

    const float maximum = static_cast<float> (maxDelaySeconds * sampleRate);
    const float ratio = std::clamp (current.rightTimeRatio, 0.5f, 1.5f);
    const float depthSamples = std::clamp (current.modulationDepth, 0.0f, 1.0f) * static_cast<float> (0.003 * sampleRate);
    const double phaseStep = 2.0 * std::numbers::pi * static_cast<double> (current.modulationRateHz) / sampleRate;
    const float ducking = std::clamp (current.ducking, 0.0f, 1.0f);

    for (std::size_t n = 0; n < count; ++n)
    {
        smoothedDelaySamples += smoothing * (targetDelaySamples - smoothedDelaySamples);
        float delayLeft = smoothedDelaySamples;
        float delayRight = std::min (smoothedDelaySamples * ratio, maximum);

        if (depthSamples > 0.0f)
        {
            // Links und rechts gegenphasig: Das Schweben macht die Echos zugleich breiter.
            const float swing = depthSamples * static_cast<float> (std::sin (modulationPhase));
            modulationPhase += phaseStep;

            if (modulationPhase > 2.0 * std::numbers::pi)
                modulationPhase -= 2.0 * std::numbers::pi;

            delayLeft += depthSamples + swing;
            delayRight += depthSamples - swing;
        }

        // Lesen vor dem Schreiben: Das Echo ist der Eingang von vor delay Samples plus Rückkopplung.
        const auto echoLeft = highCutLeft.processSample (lowCutLeft.processSample (left.read (delayLeft)));
        const auto echoRight = highCutRight.processSample (lowCutRight.processSample (right.read (delayRight)));

        if (current.pingPong)
        {
            // Eingang nur links hinein (Mono-Summe), Rückkopplung über Kreuz: L → R → L.
            left.push (0.5f * (inLeft[n] + inRight[n]) + current.feedback * echoRight);
            right.push (current.feedback * echoLeft);
        }
        else
        {
            left.push (inLeft[n] + current.feedback * echoLeft);
            right.push (inRight[n] + current.feedback * echoRight);
        }

        float outputGain = 1.0f;

        if (ducking > 0.0f)
        {
            const float level = std::max (std::abs (inLeft[n]), std::abs (inRight[n]));
            duckEnvelope += (level > duckEnvelope ? duckAttack : duckRelease) * (level - duckEnvelope);
            outputGain = 1.0f / (1.0f + ducking * 12.0f * duckEnvelope);
        }

        outLeft[n] = echoLeft * outputGain;
        outRight[n] = echoRight * outputGain;
    }
}

} // namespace fk::dsp::delay
