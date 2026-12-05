#include "fk/dsp/modulation/RotarySpeaker.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::modulation
{

namespace
{
constexpr float crossoverHz = 800.0f;
constexpr double hornSlowHz = 0.8;
constexpr double hornFastHz = 6.7;
constexpr double drumSlowHz = 0.67;
constexpr double drumFastHz = 5.7;
constexpr double hornSeconds = 0.8; ///< Zeit, in der das Horn den größten Teil eines Wechsels schafft
constexpr double drumSeconds = 3.5;
constexpr double hornDopplerMs = 0.5; ///< größte Laufzeitschwankung (Radius des Horns ≈ 18 cm)
constexpr double drumDopplerMs = 0.15;
constexpr float hornTremolo = 0.6f; ///< größte Lautstärkeschwankung
constexpr float drumTremolo = 0.35f;
constexpr double baseDelayMs = 1.0;
} // namespace

void RotarySpeaker::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    splitter.prepare (sampleRate);
    const std::array<float, 1> crossover { crossoverHz };
    splitter.setCrossovers (crossover);
    tube.prepare (sampleRate);
    horn.line.prepare (static_cast<std::size_t> (0.004 * sampleRate) + 8);
    drum.line.prepare (static_cast<std::size_t> (0.004 * sampleRate) + 8);
    horn.acceleration = 1.0 - std::exp (-1.0 / (hornSeconds * sampleRate));
    drum.acceleration = 1.0 - std::exp (-1.0 / (drumSeconds * sampleRate));
    reset();
}

void RotarySpeaker::reset() noexcept
{
    splitter.reset();
    tube.reset();

    for (Rotor* rotor : { &horn, &drum })
    {
        rotor->line.reset();
        rotor->phase = 0.0;
        rotor->rateHz = rotor->targetHz;
    }
}

void RotarySpeaker::setSpeed (Speed speed) noexcept
{
    horn.targetHz = speed == Speed::fast ? hornFastHz : speed == Speed::slow ? hornSlowHz : 0.0;
    drum.targetHz = speed == Speed::fast ? drumFastHz : speed == Speed::slow ? drumSlowHz : 0.0;
}

void RotarySpeaker::setDriveDb (float driveDb) noexcept
{
    driveLinear = std::pow (10.0f, driveDb / 20.0f);
    tube.setDriveDb (driveDb);
}

void RotarySpeaker::setDepth (float newDepth) noexcept
{
    depth = std::clamp (newDepth, 0.0f, 1.0f);
}

void RotarySpeaker::setBalance (float newBalance) noexcept
{
    balance = std::clamp (newBalance, 0.0f, 1.0f);
}

void RotarySpeaker::setWidth (float newWidth) noexcept
{
    width = std::clamp (newWidth, 0.0f, 1.0f);
}

void RotarySpeaker::setMix (float newMix) noexcept
{
    mix = std::clamp (newMix, 0.0f, 1.0f);
}

float RotarySpeaker::getHornRateHz() const noexcept
{
    return static_cast<float> (horn.rateHz);
}

float RotarySpeaker::getDrumRateHz() const noexcept
{
    return static_cast<float> (drum.rateHz);
}

void RotarySpeaker::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());
    const float hornGain = std::min (1.0f, 2.0f * balance);
    const float drumGain = std::min (1.0f, 2.0f * (1.0f - balance));
    const float baseDelay = static_cast<float> (baseDelayMs * 0.001 * sampleRate);

    // Zwei Mikrofone im Winkel bis 90° (width 1): Das rechte hört die Drehung später.
    const double microphoneOffset = 0.25 * static_cast<double> (width);

    // Ein Rotor an einem Mikrofon: Laufzeit und Lautstärke schwanken mit dem Winkel.
    const auto hear = [this, baseDelay] (const Rotor& rotor, double offset, double dopplerMs, float tremolo)
    {
        const double angle = 2.0 * std::numbers::pi * (rotor.phase + offset);
        const float swing = static_cast<float> (std::sin (angle));
        const float towards = static_cast<float> (std::cos (angle)); // +1: Öffnung zeigt zum Mikrofon
        const float delaySamples = baseDelay + depth * static_cast<float> (dopplerMs * 0.001 * sampleRate) * swing;
        return rotor.line.read (delaySamples) * (1.0f - depth * tremolo * (0.5f - 0.5f * towards));
    };

    for (std::size_t n = 0; n < count; ++n)
    {
        const float dryLeft = left[n];
        const float dryRight = right[n];

        // Der Verstärker: Röhrenstufe, deren Kleinsignalverstärkung zurückgenommen wird.
        const float amplified = tube.processSample (0.5f * (dryLeft + dryRight)) / driveLinear;
        const auto bands = splitter.processSample (amplified);
        drum.line.push (bands[0]);
        horn.line.push (bands[1]);

        const float wetLeft = hornGain * hear (horn, 0.0, hornDopplerMs, hornTremolo) +
                              drumGain * hear (drum, 0.0, drumDopplerMs, drumTremolo);
        const float wetRight = hornGain * hear (horn, microphoneOffset, hornDopplerMs, hornTremolo) +
                               drumGain * hear (drum, microphoneOffset, drumDopplerMs, drumTremolo);

        left[n] = dryLeft * (1.0f - mix) + wetLeft * mix;
        right[n] = dryRight * (1.0f - mix) + wetRight * mix;

        for (Rotor* rotor : { &horn, &drum })
        {
            rotor->rateHz += rotor->acceleration * (rotor->targetHz - rotor->rateHz);
            rotor->phase += rotor->rateHz / sampleRate;

            if (rotor->phase >= 1.0)
                rotor->phase -= 1.0;
        }
    }
}

} // namespace fk::dsp::modulation
