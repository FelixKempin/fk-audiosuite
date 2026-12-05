#include "fk/dsp/dynamics/Compressor.h"

#include "fk/dsp/units/Decibels.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace fk::dsp::dynamics
{

void Compressor::prepare (double sampleRate, double maxLookaheadMs)
{
    assert (sampleRate > 0.0 && maxLookaheadMs >= 0.0);
    currentSampleRate = sampleRate;
    maxLookaheadSamples = static_cast<std::size_t> (std::ceil (maxLookaheadMs * 0.001 * sampleRate));
    lookaheadSamples = std::min (lookaheadSamples, maxLookaheadSamples);

    for (auto& delayLine : lookaheadDelays)
        delayLine.prepare (maxLookaheadSamples);

    envelope.prepare (sampleRate);
    const float frequency = detectorHighPassHz;
    detectorHighPassHz = -1.0f; // Koeffizienten für die neue Abtastrate neu rechnen
    setDetectorHighPassHz (frequency);
    reset();
}

void Compressor::reset() noexcept
{
    envelope.reset();

    for (auto& filter : detectorFilters)
        filter.reset();

    for (auto& delayLine : lookaheadDelays)
        delayLine.reset();

    currentReductionDb = 0.0f;
}

void Compressor::setThresholdDb (float thresholdDb) noexcept
{
    gainComputer.setThresholdDb (thresholdDb);
}

void Compressor::setRatio (float ratio) noexcept
{
    gainComputer.setRatio (ratio);
}

void Compressor::setKneeDb (float kneeDb) noexcept
{
    gainComputer.setKneeDb (kneeDb);
}

void Compressor::setAttackMs (double attackMs) noexcept
{
    envelope.setAttackMs (attackMs);
}

void Compressor::setReleaseMs (double releaseMs) noexcept
{
    envelope.setReleaseMs (releaseMs);
}

void Compressor::setMakeupGainDb (float newMakeupDb) noexcept
{
    makeupDb = newMakeupDb;
}

void Compressor::setAutoMakeup (bool shouldCompensate) noexcept
{
    autoMakeup = shouldCompensate;
}

void Compressor::setDetectorHighPassHz (float frequencyHz) noexcept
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

    for (auto& filter : detectorFilters)
        filter.setCoefficients (coefficients);
}

void Compressor::setLookaheadSamples (std::size_t samples) noexcept
{
    lookaheadSamples = std::min (samples, maxLookaheadSamples);
}

void Compressor::setMix (float newMix) noexcept
{
    mix = std::clamp (newMix, 0.0f, 1.0f);
}

float Compressor::getAutoMakeupDb() const noexcept
{
    // Die Hälfte dessen, was die Kennlinie bei 0 dBFS abzieht: gleicht übliches Material ungefähr aus,
    // ohne leise Stellen über Gebühr anzuheben.
    return autoMakeup ? -0.5f * gainComputer.computeGainReductionDb (0.0f) : 0.0f;
}

std::size_t Compressor::getLatencySamples() const noexcept
{
    return lookaheadSamples;
}

void Compressor::process (std::span<float> left, std::span<float> right) noexcept
{
    process (left, right, left, right);
}

void Compressor::process (std::span<float> left,
                          std::span<float> right,
                          std::span<const float> detectLeft,
                          std::span<const float> detectRight) noexcept
{
    assert (left.size() == right.size() && detectLeft.size() >= left.size() && detectRight.size() >= left.size());

    const float makeupGain = units::decibelsToGain (makeupDb + getAutoMakeupDb());
    const bool filterDetector = detectorHighPassHz >= 20.0f;

    for (std::size_t i = 0; i < left.size(); ++i)
    {
        // Detektor: der lautere Kanal, als Pegel in dB. Erst messen, dann ändern (Detektor und Signal
        // dürfen derselbe Puffer sein).
        float detectorLeft = detectLeft[i];
        float detectorRight = detectRight[i];

        if (filterDetector)
        {
            detectorLeft = detectorFilters[0].processSample (detectorLeft);
            detectorRight = detectorFilters[1].processSample (detectorRight);
        }

        const float peak = std::max (std::abs (detectorLeft), std::abs (detectorRight));
        const float levelDb = units::gainToDecibels (peak);

        // Die Hüllkurve läuft auf der gewünschten Absenkung (positiv gerechnet), nicht auf dem
        // Signal: So wirken Attack und Release direkt auf das Hörbare, die Pegeländerung.
        const float wantedReduction = -gainComputer.computeGainReductionDb (levelDb);
        const float smoothedReduction = envelope.processSample (wantedReduction);

        // Vorausschau: Das Signal kommt später an als seine Messung. Auch der unbearbeitete Anteil
        // läuft durch die Verzögerung, damit beide beim Mischen zeitgleich sind.
        const float inputLeft = lookaheadDelays[0].pushAndRead (left[i], lookaheadSamples);
        const float inputRight = lookaheadDelays[1].pushAndRead (right[i], lookaheadSamples);

        const float wetGain = units::decibelsToGain (-smoothedReduction) * makeupGain;
        const float gain = 1.0f + mix * (wetGain - 1.0f);
        left[i] = inputLeft * gain;
        right[i] = inputRight * gain;
    }

    currentReductionDb = -envelope.getCurrentValue();
}

float Compressor::getCurrentGainReductionDb() const noexcept
{
    return currentReductionDb;
}

} // namespace fk::dsp::dynamics
