#include "fk/dsp/nonlinear/TapeSaturation.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace fk::dsp::nonlinear
{

namespace
{
constexpr int oversamplingFactor = 4;
constexpr double bumpHz = 80.0;
constexpr float maxBias = 0.5f;
} // namespace

void TapeSaturation::prepare (double sampleRate, std::size_t newMaxBlockSize)
{
    assert (sampleRate > 0.0 && newMaxBlockSize > 0);
    currentSampleRate = sampleRate;
    maxBlockSize = newMaxBlockSize;

    for (Channel& channel : channels)
    {
        channel.oversampler.prepare (oversamplingFactor, maxBlockSize);
        channel.dryDelay.prepare (channel.oversampler.getLatencySamples());
        channel.tone.prepare (sampleRate, filters::OnePole::Mode::lowPass, 20000.0);
        channel.dcBlocker.prepare (sampleRate, filters::OnePole::Mode::highPass, 10.0);
        channel.dry.assign (maxBlockSize, 0.0f);
    }

    updateBump();
    reset();
}

void TapeSaturation::reset() noexcept
{
    for (Channel& channel : channels)
    {
        channel.oversampler.reset();
        channel.dryDelay.reset();
        channel.bump.reset();
        channel.tone.reset();
        channel.dcBlocker.reset();
    }
}

void TapeSaturation::setDriveDb (float driveDb) noexcept
{
    driveLinear = std::pow (10.0f, driveDb / 20.0f);
    compensation = std::pow (10.0f, -0.5f * driveDb / 20.0f);
}

void TapeSaturation::setBias (float newBias) noexcept
{
    bias = std::clamp (newBias, 0.0f, 1.0f) * maxBias;
}

void TapeSaturation::setBumpDb (float newBumpDb) noexcept
{
    if (newBumpDb == bumpDb)
        return;

    bumpDb = newBumpDb;
    updateBump();
}

void TapeSaturation::updateBump() noexcept
{
    const auto coefficients = filters::Biquad<float>::makeCoefficients (
        filters::FilterType::peak, currentSampleRate, bumpHz, 0.9, static_cast<double> (bumpDb));

    for (Channel& channel : channels)
        channel.bump.setCoefficients (coefficients);
}

void TapeSaturation::setToneHz (float toneHz) noexcept
{
    for (Channel& channel : channels)
        channel.tone.setCutoff (static_cast<double> (toneHz));
}

void TapeSaturation::setOutputDb (float outputDb) noexcept
{
    outputLinear = std::pow (10.0f, outputDb / 20.0f);
}

void TapeSaturation::setMix (float newMix) noexcept
{
    mix = std::clamp (newMix, 0.0f, 1.0f);
}

std::size_t TapeSaturation::getLatencySamples() const noexcept
{
    return channels[0].oversampler.getLatencySamples();
}

float TapeSaturation::shape (float input) const noexcept
{
    // tanh um den Arbeitspunkt bias; der Gleichanteil bei Stille wird abgezogen und die Steigung
    // im Arbeitspunkt (1 − tanh²) herausgerechnet, damit kleine Signale mit Drive durchgehen.
    const float rest = std::tanh (bias);
    return (std::tanh (driveLinear * input + bias) - rest) / (1.0f - rest * rest) * compensation;
}

void TapeSaturation::process (std::span<float> left, std::span<float> right) noexcept
{
    assert (left.size() == right.size() && maxBlockSize > 0);
    const std::size_t latency = getLatencySamples();
    const std::array<std::span<float>, 2> signals { left, right };

    for (std::size_t position = 0; position < left.size(); position += maxBlockSize)
    {
        const std::size_t count = std::min (maxBlockSize, left.size() - position);

        for (std::size_t c = 0; c < channels.size(); ++c)
        {
            Channel& channel = channels[c];
            const std::span<float> chunk = signals[c].subspan (position, count);

            for (std::size_t i = 0; i < count; ++i)
                channel.dry[i] = channel.dryDelay.pushAndRead (chunk[i], latency);

            const std::span<float> high = channel.oversampler.upsample (chunk);

            for (float& sample : high)
                sample = shape (sample);

            channel.oversampler.downsample (chunk);

            for (std::size_t i = 0; i < count; ++i)
            {
                const float wet = channel.tone.processSample (
                    channel.bump.processSample (channel.dcBlocker.processSample (chunk[i])));
                chunk[i] = (wet * mix + channel.dry[i] * (1.0f - mix)) * outputLinear;
            }
        }
    }
}

} // namespace fk::dsp::nonlinear
