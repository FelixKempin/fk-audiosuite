#include "fk/dsp/dynamics/TubeCompressor.h"

#include "fk/dsp/units/Decibels.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace fk::dsp::dynamics
{

namespace
{
constexpr float kneeDb = 12.0f;
constexpr double powerWindowMs = 8.0;
constexpr double slowAttackMs = 250.0;
constexpr double slowReleaseFactor = 5.0;
constexpr int oversamplingFactor = 2;
} // namespace

void TubeCompressor::prepare (double sampleRate, std::size_t newMaxBlockSize)
{
    assert (sampleRate > 0.0 && newMaxBlockSize > 0);
    currentSampleRate = sampleRate;
    maxBlockSize = newMaxBlockSize;
    gainComputer.setKneeDb (kneeDb);
    powerCoefficient = static_cast<float> (std::exp (-1.0 / (powerWindowMs * 0.001 * sampleRate)));
    fastEnvelope.prepare (sampleRate);
    slowEnvelope.prepare (sampleRate);
    slowEnvelope.setAttackMs (slowAttackMs);

    for (Channel& channel : channels)
    {
        channel.oversampler.prepare (oversamplingFactor, maxBlockSize);
        channel.tube.prepare (sampleRate * oversamplingFactor);
        channel.dryDelay.prepare (channel.oversampler.getLatencySamples());
        channel.dry.assign (maxBlockSize, 0.0f);
    }

    const float frequency = detectorHighPassHz;
    detectorHighPassHz = -1.0f;
    setDetectorHighPassHz (frequency);
    reset();
}

void TubeCompressor::reset() noexcept
{
    for (Channel& channel : channels)
    {
        channel.oversampler.reset();
        channel.tube.reset();
        channel.dryDelay.reset();
        channel.detectorFilter.reset();
    }

    fastEnvelope.reset();
    slowEnvelope.reset();
    power = 0.0f;
    currentReductionDb = 0.0f;
}

void TubeCompressor::setThresholdDb (float thresholdDb) noexcept
{
    gainComputer.setThresholdDb (thresholdDb);
}

void TubeCompressor::setRatio (float ratio) noexcept
{
    gainComputer.setRatio (ratio);
}

void TubeCompressor::setAttackMs (double attackMs) noexcept
{
    fastEnvelope.setAttackMs (attackMs);
}

void TubeCompressor::setReleaseMs (double releaseMs) noexcept
{
    fastEnvelope.setReleaseMs (releaseMs);
    slowEnvelope.setReleaseMs (releaseMs * slowReleaseFactor);
}

void TubeCompressor::setDriveDb (float driveDb) noexcept
{
    driveLinear = units::decibelsToGain (driveDb);

    for (Channel& channel : channels)
        channel.tube.setDriveDb (driveDb);
}

void TubeCompressor::setCharacter (float character) noexcept
{
    for (Channel& channel : channels)
        channel.tube.setBias (character);
}

void TubeCompressor::setOutputDb (float outputDb) noexcept
{
    outputLinear = units::decibelsToGain (outputDb);
}

void TubeCompressor::setMix (float newMix) noexcept
{
    mix = std::clamp (newMix, 0.0f, 1.0f);
}

void TubeCompressor::setDetectorHighPassHz (float frequencyHz) noexcept
{
    if (frequencyHz == detectorHighPassHz)
        return;

    detectorHighPassHz = frequencyHz;

    if (frequencyHz < 20.0f)
        return;

    const auto coefficients = filters::Biquad<float>::makeCoefficients (
        filters::FilterType::highPass,
        currentSampleRate,
        std::min (static_cast<double> (frequencyHz), currentSampleRate * 0.45),
        0.707);

    for (Channel& channel : channels)
        channel.detectorFilter.setCoefficients (coefficients);
}

std::size_t TubeCompressor::getLatencySamples() const noexcept
{
    return channels[0].oversampler.getLatencySamples();
}

float TubeCompressor::getCurrentGainReductionDb() const noexcept
{
    return currentReductionDb;
}

float TubeCompressor::computeGainReductionDb (float inputLevelDb) const noexcept
{
    return gainComputer.computeGainReductionDb (inputLevelDb);
}

void TubeCompressor::process (std::span<float> left, std::span<float> right) noexcept
{
    process (left, right, left, right);
}

void TubeCompressor::process (std::span<float> left,
                              std::span<float> right,
                              std::span<const float> detectLeft,
                              std::span<const float> detectRight) noexcept
{
    assert (left.size() == right.size() && detectLeft.size() >= left.size() && detectRight.size() >= left.size());
    assert (maxBlockSize > 0);

    for (std::size_t position = 0; position < left.size(); position += maxBlockSize)
    {
        const std::size_t count = std::min (maxBlockSize, left.size() - position);
        processChunk (left.subspan (position, count),
                      right.subspan (position, count),
                      detectLeft.subspan (position, count),
                      detectRight.subspan (position, count));
    }
}

void TubeCompressor::processChunk (std::span<float> left,
                                   std::span<float> right,
                                   std::span<const float> detectLeft,
                                   std::span<const float> detectRight) noexcept
{
    const bool filterDetector = detectorHighPassHz >= 20.0f;
    const std::size_t latency = getLatencySamples();

    for (std::size_t i = 0; i < left.size(); ++i)
    {
        // Erst messen, dann ändern: Messsignal und Signal dürfen derselbe Puffer sein.
        float detectorLeft = detectLeft[i];
        float detectorRight = detectRight[i];

        if (filterDetector)
        {
            detectorLeft = channels[0].detectorFilter.processSample (detectorLeft);
            detectorRight = channels[1].detectorFilter.processSample (detectorRight);
        }

        // Effektivwert: Leistung beider Kanäle gemittelt und geglättet. Der Faktor 2 gleicht aus,
        // dass ein Sinus im Mittel die halbe Leistung seiner Spitze hat (Sinus mit Spitze 1 = 0 dB).
        const float instant = detectorLeft * detectorLeft + detectorRight * detectorRight;
        power = powerCoefficient * power + (1.0f - powerCoefficient) * instant;
        const float levelDb = units::gainToDecibels (std::sqrt (power));

        const float wanted = -gainComputer.computeGainReductionDb (levelDb);
        const float reduction = std::max (fastEnvelope.processSample (wanted), slowEnvelope.processSample (wanted));
        const float gain = units::decibelsToGain (-reduction);

        channels[0].dry[i] = channels[0].dryDelay.pushAndRead (left[i], latency);
        channels[1].dry[i] = channels[1].dryDelay.pushAndRead (right[i], latency);
        left[i] *= gain;
        right[i] *= gain;
    }

    currentReductionDb = -std::max (fastEnvelope.getCurrentValue(), slowEnvelope.getCurrentValue());

    // Röhrenstufe bei doppelter Abtastrate. Sie verstärkt kleine Signale um den Drive; das wird
    // hier zurückgenommen, sodass Drive nur die Färbung ändert.
    const float wetGain = mix * outputLinear / driveLinear;
    const float dryGain = (1.0f - mix) * outputLinear;
    const std::array<std::span<float>, 2> signals { left, right };

    for (std::size_t c = 0; c < channels.size(); ++c)
    {
        Channel& channel = channels[c];
        const std::span<float> high = channel.oversampler.upsample (signals[c]);
        channel.tube.process (high);
        channel.oversampler.downsample (signals[c]);

        for (std::size_t i = 0; i < signals[c].size(); ++i)
            signals[c][i] = signals[c][i] * wetGain + channel.dry[i] * dryGain;
    }
}

} // namespace fk::dsp::dynamics
