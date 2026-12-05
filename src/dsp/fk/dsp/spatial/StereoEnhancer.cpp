#include "fk/dsp/spatial/StereoEnhancer.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace fk::dsp::spatial
{

namespace
{
constexpr double enhanceDelayMs = 13.0;
constexpr double enhanceHighPassHz = 250.0;
constexpr double meterSeconds = 0.3;
} // namespace

void StereoEnhancer::prepare (double sampleRate)
{
    assert (sampleRate > 0.0);
    currentSampleRate = sampleRate;
    enhanceDelaySamples = static_cast<std::size_t> (enhanceDelayMs * 0.001 * sampleRate);
    enhanceDelay.prepare (enhanceDelaySamples);
    enhanceHighPass.setCoefficients (
        filters::Biquad<float>::makeCoefficients (filters::FilterType::highPass, sampleRate, enhanceHighPassHz, 0.707));
    meterCoefficient = static_cast<float> (std::exp (-1.0 / (meterSeconds * sampleRate)));
    const float frequency = bassMonoHz;
    bassMonoHz = -1.0f;
    setBassMonoHz (frequency);
    reset();
}

void StereoEnhancer::reset() noexcept
{
    sideHighPass.reset();
    enhanceHighPass.reset();
    enhanceDelay.reset();
    sumLeftRight = 0.0f;
    sumLeftLeft = 0.0f;
    sumRightRight = 0.0f;
}

void StereoEnhancer::setWidth (float newWidth) noexcept
{
    width = std::clamp (newWidth, 0.0f, 2.0f);
}

void StereoEnhancer::setBassMonoHz (float frequencyHz) noexcept
{
    if (frequencyHz == bassMonoHz)
        return;

    // Aus dem Aus-Zustand kommend beginnt der Hochpass ohne alten Zustand.
    if (bassMonoHz < 20.0f)
        sideHighPass.reset();

    bassMonoHz = frequencyHz;

    if (frequencyHz >= 20.0f)
        sideHighPass.setCoefficients (filters::Biquad<float>::makeCoefficients (
            filters::FilterType::highPass,
            currentSampleRate,
            std::min (static_cast<double> (frequencyHz), currentSampleRate * 0.45),
            0.707));
}

void StereoEnhancer::setEnhance (float amount) noexcept
{
    enhance = std::clamp (amount, 0.0f, 1.0f);
}

void StereoEnhancer::process (std::span<float> left, std::span<float> right) noexcept
{
    assert (left.size() == right.size());
    const bool bassMono = bassMonoHz >= 20.0f;

    for (std::size_t i = 0; i < left.size(); ++i)
    {
        const float mid = 0.5f * (left[i] + right[i]);
        float side = 0.5f * (left[i] - right[i]) * width;

        if (bassMono)
            side = sideHighPass.processSample (side);

        // Die verzögerte Mitte läuft immer mit, damit Enhance ohne Sprung einsetzt.
        const float widened = enhanceHighPass.processSample (enhanceDelay.pushAndRead (mid, enhanceDelaySamples));
        side += enhance * widened;

        left[i] = mid + side;
        right[i] = mid - side;

        sumLeftRight = meterCoefficient * sumLeftRight + (1.0f - meterCoefficient) * left[i] * right[i];
        sumLeftLeft = meterCoefficient * sumLeftLeft + (1.0f - meterCoefficient) * left[i] * left[i];
        sumRightRight = meterCoefficient * sumRightRight + (1.0f - meterCoefficient) * right[i] * right[i];
    }
}

float StereoEnhancer::getCorrelation() const noexcept
{
    const float energy = std::sqrt (sumLeftLeft * sumRightRight);
    return energy > 1e-12f ? std::clamp (sumLeftRight / energy, -1.0f, 1.0f) : 0.0f;
}

} // namespace fk::dsp::spatial
