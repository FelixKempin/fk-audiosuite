#include "fk/dsp/dynamics/Limiter.h"

#include "fk/dsp/units/Decibels.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace fk::dsp::dynamics
{

namespace
{
constexpr double slowAttackMs = 80.0;
constexpr double slowReleaseMs = 800.0;
} // namespace

void Limiter::prepare (double sampleRate, double lookaheadMs)
{
    assert (sampleRate > 0.0 && lookaheadMs >= 0.0);

    lookaheadSamples = static_cast<std::size_t> (std::ceil (lookaheadMs * 0.001 * sampleRate));
    leftDelay.prepare (lookaheadSamples);
    rightDelay.prepare (lookaheadSamples);

    // Fenster = Lookahead + 1: Es muss auch das Sample enthalten, das gerade verzögert
    // ausgegeben wird, sonst kann genau dieses den Ceiling um ein paar Tausendstel dB reißen.
    peakWindow.prepare (lookaheadSamples + 1);

    // Die Rampe ist um die Laufzeit der True-Peak-Messung kürzer als die Vorausschau: Deren Wert
    // kommt entsprechend später, und die Rampe muss trotzdem unten sein, wenn die Spitze erscheint.
    const std::size_t truePeakDelay = analysis::TruePeakMeter::getLatencySamples();
    const std::size_t rampLength = lookaheadSamples > truePeakDelay ? lookaheadSamples - truePeakDelay + 1 : 1;
    rampWindow.assign (rampLength, 0.0f);

    // Attack 0: Die Absenkung greift sofort, die Vorausschau liefert die Zeit dafür.
    releaseEnvelope.prepare (sampleRate);
    releaseEnvelope.setAttackMs (0.0);
    slowEnvelope.prepare (sampleRate);
    slowEnvelope.setAttackMs (slowAttackMs);
    slowEnvelope.setReleaseMs (slowReleaseMs);
    reset();
}

void Limiter::reset() noexcept
{
    leftDelay.reset();
    rightDelay.reset();
    leftTruePeak.reset();
    rightTruePeak.reset();
    peakWindow.reset();
    std::fill (rampWindow.begin(), rampWindow.end(), 0.0f);
    rampSum = 0.0;
    rampIndex = 0;
    releaseEnvelope.reset();
    slowEnvelope.reset();
    currentReductionDb = 0.0f;
}

void Limiter::setCeilingDb (float ceilingDb) noexcept
{
    ceilingLinear = units::decibelsToGain (ceilingDb);
}

void Limiter::setReleaseMs (double releaseMs) noexcept
{
    releaseEnvelope.setReleaseMs (releaseMs);
}

void Limiter::setTruePeak (bool shouldMeasureTruePeak) noexcept
{
    truePeak = shouldMeasureTruePeak;
}

void Limiter::setAutoRelease (bool shouldAdapt) noexcept
{
    autoRelease = shouldAdapt;
}

void Limiter::process (std::span<float> left, std::span<float> right) noexcept
{
    assert (left.size() == right.size());
    float gain = 1.0f;

    for (std::size_t i = 0; i < left.size(); ++i)
    {
        // Die Messung läuft immer mit, damit ihr Zustand beim Einschalten stimmt.
        const float between = std::max (leftTruePeak.processSample (left[i]), rightTruePeak.processSample (right[i]));
        const float samplePeak = std::max (std::abs (left[i]), std::abs (right[i]));
        const float peak = peakWindow.push (truePeak ? std::max (samplePeak, between) : samplePeak);

        // Nötige Absenkung linear rechnen, nicht in dB: Der Umweg über log/pow in float würde
        // den Ceiling um Rundungsfehler überschreiten, und "Brickwall" heißt: nie darüber.
        const float wantedReduction =
            peak > ceilingLinear ? 1.0f - ceilingLinear / peak : 0.0f; // 0 = keine, 1 = volle Absenkung
        float reduction = releaseEnvelope.processSample (wantedReduction);
        const float slowReduction = slowEnvelope.processSample (wantedReduction);

        if (autoRelease)
            reduction = std::max (reduction, slowReduction);

        // Gleitender Mittelwert: der älteste Wert geht aus der Summe, der neue hinein.
        rampSum += static_cast<double> (reduction) - static_cast<double> (rampWindow[rampIndex]);
        rampWindow[rampIndex] = reduction;
        rampIndex = rampIndex + 1 == rampWindow.size() ? 0 : rampIndex + 1;
        gain = 1.0f - static_cast<float> (std::max (0.0, rampSum) / static_cast<double> (rampWindow.size()));

        // Verstärkung auf das verzögerte Signal: Die Spitze, für die wir absenken, kommt erst jetzt an.
        const float delayedLeft = leftDelay.pushAndRead (left[i], lookaheadSamples);
        const float delayedRight = rightDelay.pushAndRead (right[i], lookaheadSamples);

        // Sicherung gegen Rundungsfehler der laufenden Summe: Kein Sample verlässt den Limiter über dem Ceiling.
        const float delayedPeak = std::max (std::abs (delayedLeft), std::abs (delayedRight));

        if (delayedPeak * gain > ceilingLinear)
            gain = ceilingLinear / delayedPeak;

        left[i] = delayedLeft * gain;
        right[i] = delayedRight * gain;
    }

    currentReductionDb = units::gainToDecibels (gain);
}

std::size_t Limiter::getLatencySamples() const noexcept
{
    return lookaheadSamples;
}

float Limiter::getCurrentGainReductionDb() const noexcept
{
    return currentReductionDb;
}

} // namespace fk::dsp::dynamics
