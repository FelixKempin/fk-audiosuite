#include "fk/dsp/delay/TubeDelay.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::delay
{

namespace
{
constexpr double lowCutHz = 150.0;
constexpr double wowHz = 0.7;
constexpr double flutterHz = 6.1;
constexpr double wowMs = 1.5; ///< größte Schwankung bei wowFlutter = 1
constexpr double flutterMs = 0.25;
constexpr double channelDetune = 1.07; ///< rechter Kanal schwankt etwas schneller: das Echo wird breit
} // namespace

void TubeDelay::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;

    for (Channel& channel : channels)
    {
        channel.line.prepare (static_cast<std::size_t> ((maxDelaySeconds + 0.01) * sampleRate) + 8);
        channel.lowCut.prepare (sampleRate, filters::OnePole::Mode::highPass, lowCutHz);
        channel.tone.prepare (sampleRate, filters::OnePole::Mode::lowPass, current.toneHz);
        channel.tube.prepare (sampleRate);
    }

    smoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.05 * sampleRate)));
    setSettings (current);
    reset();
}

void TubeDelay::reset() noexcept
{
    snapToTarget = true;

    for (Channel& channel : channels)
    {
        channel.line.reset();
        channel.lowCut.reset();
        channel.tone.reset();
        channel.tube.reset();
        channel.wowPhase = 0.0;
        channel.flutterPhase = 0.0;
    }
}

void TubeDelay::setSettings (const Settings& settings) noexcept
{
    current = settings;
    current.feedback = std::clamp (current.feedback, 0.0f, 1.1f);
    current.wowFlutter = std::clamp (current.wowFlutter, 0.0f, 1.0f);
    targetDelaySamples = std::clamp (static_cast<float> (static_cast<double> (current.delaySeconds) * sampleRate),
                                     FractionalDelayLine::minimumDelay,
                                     static_cast<float> (maxDelaySeconds * sampleRate));
    driveLinear = std::pow (10.0f, current.driveDb / 20.0f);

    for (Channel& channel : channels)
    {
        channel.tone.setCutoff (current.toneHz);
        channel.tube.setDriveDb (current.driveDb);
    }
}

void TubeDelay::process (std::span<const float> inLeft,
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

    const float wowSamples = current.wowFlutter * static_cast<float> (wowMs * 0.001 * sampleRate);
    const float flutterSamples = current.wowFlutter * static_cast<float> (flutterMs * 0.001 * sampleRate);
    const std::array<std::span<const float>, 2> inputs { inLeft, inRight };
    const std::array<std::span<float>, 2> outputs { outLeft, outRight };

    for (std::size_t n = 0; n < count; ++n)
    {
        smoothedDelaySamples += smoothing * (targetDelaySamples - smoothedDelaySamples);

        for (std::size_t c = 0; c < channels.size(); ++c)
        {
            Channel& channel = channels[c];
            const double detune = c == 0 ? 1.0 : channelDetune;
            float delay = smoothedDelaySamples;

            if (current.wowFlutter > 0.0f)
            {
                // Die Schwankung liegt ganz oberhalb der eingestellten Zeit, damit sie nie unter null fällt.
                delay += wowSamples * (1.0f + static_cast<float> (std::sin (channel.wowPhase))) +
                         flutterSamples * (1.0f + static_cast<float> (std::sin (channel.flutterPhase)));
                channel.wowPhase = std::fmod (channel.wowPhase + 2.0 * std::numbers::pi * wowHz * detune / sampleRate,
                                              2.0 * std::numbers::pi);
                channel.flutterPhase =
                    std::fmod (channel.flutterPhase + 2.0 * std::numbers::pi * flutterHz * detune / sampleRate,
                               2.0 * std::numbers::pi);
            }

            // Ein Umlauf: Band lesen, Bass und Höhen beschneiden, durch die Röhre, zurück aufs Band.
            // Die Röhre verstärkt kleine Signale um den Drive; das wird zurückgenommen.
            const float echo = channel.tone.processSample (channel.lowCut.processSample (channel.line.read (delay)));
            const float coloured = channel.tube.processSample (echo) / driveLinear;
            channel.line.push (inputs[c][n] + current.feedback * coloured);
            outputs[c][n] = coloured;
        }
    }
}

} // namespace fk::dsp::delay
