#include "fk/dsp/generators/SignalGenerator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::generators
{

namespace
{
constexpr double sweepStartHz = 20.0;
constexpr double sweepEndHz = 20000.0;
constexpr float whiteRms = 0.5773503f;    ///< Effektivwert von gleichverteiltem Rauschen in ±1 (1/√3)
constexpr float pinkScale = 0.11f * 3.1f; ///< bringt das rosa Rauschen auf denselben Effektivwert wie das weiße
} // namespace

void SignalGenerator::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    reset();
}

void SignalGenerator::reset() noexcept
{
    phase = 0.0;
    sweepPosition = 0.0;
    pinkState = {};
}

void SignalGenerator::setType (Type newType) noexcept
{
    type = newType;
}

void SignalGenerator::setFrequencyHz (float newFrequencyHz) noexcept
{
    frequencyHz = std::clamp (static_cast<double> (newFrequencyHz), 1.0, sampleRate * 0.49);
}

void SignalGenerator::setLevelDb (float levelDb) noexcept
{
    level = std::pow (10.0f, levelDb / 20.0f);
}

void SignalGenerator::setSweepSeconds (float seconds) noexcept
{
    sweepSeconds = std::max (0.5, static_cast<double> (seconds));
}

float SignalGenerator::nextWhite() noexcept
{
    // Linearer Kongruenzgenerator: schnell, ohne Zustand außerhalb, für Rauschen völlig ausreichend.
    randomState = randomState * 1664525u + 1013904223u;
    return static_cast<float> (randomState >> 8) / 8388608.0f - 1.0f;
}

void SignalGenerator::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());

    for (std::size_t n = 0; n < count; ++n)
    {
        float sample = 0.0f;

        switch (type)
        {
            case Type::sine:
                sample = level * static_cast<float> (std::sin (2.0 * std::numbers::pi * phase));
                phase += frequencyHz / sampleRate;
                break;

            case Type::sweep:
            {
                // Exponentiell: in jeder Oktave gleich lange.
                const double frequency = sweepStartHz * std::pow (sweepEndHz / sweepStartHz, sweepPosition);
                sample = level * static_cast<float> (std::sin (2.0 * std::numbers::pi * phase));
                phase += std::min (frequency, sampleRate * 0.49) / sampleRate;
                sweepPosition += 1.0 / (sweepSeconds * sampleRate);

                if (sweepPosition >= 1.0)
                    sweepPosition = 0.0;

                break;
            }

            case Type::whiteNoise:
                sample = level * nextWhite() / whiteRms;
                break;

            case Type::pinkNoise:
            {
                const float white = nextWhite();
                pinkState[0] = 0.99886f * pinkState[0] + white * 0.0555179f;
                pinkState[1] = 0.99332f * pinkState[1] + white * 0.0750759f;
                pinkState[2] = 0.96900f * pinkState[2] + white * 0.1538520f;
                pinkState[3] = 0.86650f * pinkState[3] + white * 0.3104856f;
                pinkState[4] = 0.55000f * pinkState[4] + white * 0.5329522f;
                pinkState[5] = -0.7616f * pinkState[5] - white * 0.0168980f;
                const float pink = pinkState[0] + pinkState[1] + pinkState[2] + pinkState[3] + pinkState[4] +
                                   pinkState[5] + pinkState[6] + white * 0.5362f;
                pinkState[6] = white * 0.115926f;
                sample = level * pink * pinkScale / whiteRms;
                break;
            }
        }

        if (phase >= 1.0)
            phase -= std::floor (phase);

        left[n] = sample;
        right[n] = sample;
    }
}

} // namespace fk::dsp::generators
