#include "fk/dsp/analysis/PitchTracker.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::analysis
{

namespace
{
constexpr std::size_t windowSize = 2048; ///< bei halber Abtastrate: 85 ms bei 48 kHz
constexpr std::size_t hopSize = 512;     ///< = 1024 Eingangssamples
constexpr double lowestHz = 27.0;
constexpr double highestHz = 2000.0;
constexpr float clarityThreshold = 0.8f;
} // namespace

void PitchTracker::prepare (double sampleRate)
{
    decimatedRate = sampleRate * 0.5;
    lowPass.setCoefficients (filters::Biquad<float>::makeCoefficients (
        filters::FilterType::lowPass, sampleRate, std::min (5000.0, sampleRate * 0.2), 0.707));
    window.assign (windowSize, 0.0f);
    ordered.assign (windowSize, 0.0f);
    nsdf.assign (static_cast<std::size_t> (decimatedRate / lowestHz) + 8, 0.0f);
    reset();
}

void PitchTracker::reset() noexcept
{
    lowPass.reset();
    std::fill (window.begin(), window.end(), 0.0f);
    takeSample = true;
    writeIndex = 0;
    sinceAnalysis = 0;
    frequencyHz = 0.0f;
    clarity = 0.0f;
}

void PitchTracker::process (std::span<const float> mono) noexcept
{
    for (const float sample : mono)
    {
        const float filtered = lowPass.processSample (sample);
        takeSample = ! takeSample;

        if (takeSample)
            continue;

        window[writeIndex] = filtered;
        writeIndex = writeIndex + 1 == windowSize ? 0 : writeIndex + 1;

        if (++sinceAnalysis >= hopSize)
        {
            sinceAnalysis = 0;
            analyse();
        }
    }
}

void PitchTracker::analyse() noexcept
{
    for (std::size_t i = 0; i < windowSize; ++i)
        ordered[i] = window[(writeIndex + i) % windowSize];

    const PitchEstimate estimate = estimatePitch (ordered, decimatedRate, lowestHz, highestHz, nsdf, clarityThreshold);
    frequencyHz = estimate.frequencyHz;
    clarity = estimate.clarity;
}

float PitchTracker::getFrequencyHz() const noexcept
{
    return frequencyHz;
}

float PitchTracker::getClarity() const noexcept
{
    return clarity;
}

} // namespace fk::dsp::analysis
