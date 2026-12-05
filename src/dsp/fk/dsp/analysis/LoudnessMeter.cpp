#include "fk/dsp/analysis/LoudnessMeter.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::analysis
{

namespace
{
constexpr double absoluteGateLufs = -70.0;
constexpr double relativeGateLu = -10.0;
constexpr double histogramStep = 0.1;

/// LUFS aus mittlerer Leistung (Summe beider Kanäle): −0,691 gleicht die K-Bewertung bei 1 kHz aus.
double lufsFor (double power) noexcept
{
    return power > 0.0 ? -0.691 + 10.0 * std::log10 (power) : static_cast<double> (LoudnessMeter::silenceLufs);
}
} // namespace

void LoudnessMeter::prepare (double sampleRate) noexcept
{
    // K-Bewertung als zwei Biquads, aus den analogen Vorgaben der Norm für jede Abtastrate
    // berechnet (bilineare Transformation; die Zahlen sind die der Norm bei 48 kHz, zurückgerechnet).
    // Stufe 1: Kuhschwanz, +4 dB oberhalb von 1,68 kHz (Wirkung des Kopfes als Kugel).
    constexpr double shelfHz = 1681.974450955533;
    constexpr double shelfGainDb = 3.999843853973347;
    constexpr double shelfQ = 0.7071752369554196;
    const double k = std::tan (std::numbers::pi * shelfHz / sampleRate);
    const double vh = std::pow (10.0, shelfGainDb / 20.0);
    const double vb = std::pow (vh, 0.4996667741545416);
    const double a0 = 1.0 + k / shelfQ + k * k;
    const Filter::Coefficients shelfCoefficients { (vh + vb * k / shelfQ + k * k) / a0,
                                                   2.0 * (k * k - vh) / a0,
                                                   (vh - vb * k / shelfQ + k * k) / a0,
                                                   2.0 * (k * k - 1.0) / a0,
                                                   (1.0 - k / shelfQ + k * k) / a0 };

    // Stufe 2: Hochpass bei 38 Hz. Der Zähler ist in der Norm nicht normiert (1, −2, 1).
    constexpr double highPassHz = 38.13547087602444;
    constexpr double highPassQ = 0.5003270373238773;
    const double kh = std::tan (std::numbers::pi * highPassHz / sampleRate);
    const double ah0 = 1.0 + kh / highPassQ + kh * kh;
    const Filter::Coefficients highPassCoefficients {
        1.0, -2.0, 1.0, 2.0 * (kh * kh - 1.0) / ah0, (1.0 - kh / highPassQ + kh * kh) / ah0
    };

    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        shelf[channel].setCoefficients (shelfCoefficients);
        highPass[channel].setCoefficients (highPassCoefficients);
    }

    blockLength = std::max<std::size_t> (1, static_cast<std::size_t> (std::lround (0.1 * sampleRate)));
    reset();
}

void LoudnessMeter::reset() noexcept
{
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        shelf[channel].reset();
        highPass[channel].reset();
        truePeak[channel].reset();
    }

    blockFill = 0;
    blockSum = 0.0;
    blockPowers = {};
    blockIndex = 0;
    blocksSeen = 0;
    histogramPower = {};
    histogramCount = {};
    maxTruePeak = 0.0f;
}

void LoudnessMeter::process (std::span<const float> left, std::span<const float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());

    for (std::size_t n = 0; n < count; ++n)
    {
        maxTruePeak =
            std::max ({ maxTruePeak, truePeak[0].processSample (left[n]), truePeak[1].processSample (right[n]) });

        const double weightedLeft = highPass[0].processSample (shelf[0].processSample (static_cast<double> (left[n])));
        const double weightedRight =
            highPass[1].processSample (shelf[1].processSample (static_cast<double> (right[n])));
        blockSum += weightedLeft * weightedLeft + weightedRight * weightedRight;

        if (++blockFill >= blockLength)
            finishBlock();
    }
}

void LoudnessMeter::finishBlock() noexcept
{
    blockPowers[blockIndex] = blockSum / static_cast<double> (blockLength);
    blockIndex = (blockIndex + 1) % shortTermBlocks;
    blockSum = 0.0;
    blockFill = 0;
    ++blocksSeen;

    // Alle 100 ms ist ein neuer 400-ms-Block fertig (75 % Überlappung): ins Histogramm, wenn er
    // über der absoluten Schwelle liegt.
    if (blocksSeen < momentaryBlocks)
        return;

    double power = 0.0;

    for (std::size_t i = 1; i <= momentaryBlocks; ++i)
        power += blockPowers[(blockIndex + shortTermBlocks - i) % shortTermBlocks];

    power /= static_cast<double> (momentaryBlocks);
    const double lufs = lufsFor (power);

    if (lufs < absoluteGateLufs)
        return;

    const auto bin = std::min (histogramBins - 1, static_cast<std::size_t> ((lufs - absoluteGateLufs) / histogramStep));
    histogramPower[bin] += power;
    ++histogramCount[bin];
}

float LoudnessMeter::loudnessOfLast (std::size_t blocks) const noexcept
{
    const std::size_t available = std::min (blocks, blocksSeen);

    if (available == 0)
        return silenceLufs;

    double power = 0.0;

    for (std::size_t i = 1; i <= available; ++i)
        power += blockPowers[(blockIndex + shortTermBlocks - i) % shortTermBlocks];

    return std::max (silenceLufs, static_cast<float> (lufsFor (power / static_cast<double> (available))));
}

float LoudnessMeter::getMomentaryLufs() const noexcept
{
    return loudnessOfLast (momentaryBlocks);
}

float LoudnessMeter::getShortTermLufs() const noexcept
{
    return loudnessOfLast (shortTermBlocks);
}

float LoudnessMeter::getIntegratedLufs() const noexcept
{
    // Erster Durchgang: Mittel aller Blöcke über −70 LUFS. Zweiter: nur die, die höchstens 10 LU darunter liegen.
    double power = 0.0;
    std::size_t blocks = 0;

    for (std::size_t bin = 0; bin < histogramBins; ++bin)
    {
        power += histogramPower[bin];
        blocks += histogramCount[bin];
    }

    if (blocks == 0)
        return silenceLufs;

    const double relativeGate = lufsFor (power / static_cast<double> (blocks)) + relativeGateLu;
    const auto firstBin =
        relativeGate <= absoluteGateLufs
            ? std::size_t { 0 }
            : std::min (histogramBins, static_cast<std::size_t> ((relativeGate - absoluteGateLufs) / histogramStep));
    power = 0.0;
    blocks = 0;

    for (std::size_t bin = firstBin; bin < histogramBins; ++bin)
    {
        power += histogramPower[bin];
        blocks += histogramCount[bin];
    }

    return blocks == 0 ? silenceLufs : static_cast<float> (lufsFor (power / static_cast<double> (blocks)));
}

float LoudnessMeter::getTruePeakDb() const noexcept
{
    return maxTruePeak > 0.0f ? 20.0f * std::log10 (maxTruePeak) : silenceLufs;
}

} // namespace fk::dsp::analysis
