#include "fk/dsp/nonlinear/HalfbandOversampler.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <numbers>

namespace fk::dsp::nonlinear
{

namespace
{
/// Länge je Stufe als k in N = 4k + 3: erste Stufe steil, die weiteren flacher.
constexpr std::array<std::size_t, 3> quarterLengths { 17, 5, 3 };

/// Kaiser-Fenster mit rund 90 dB Sperrdämpfung.
constexpr double kaiserBeta = 8.96;

/// Modifizierte Bessel-Funktion nullter Ordnung (Potenzreihe), für das Kaiser-Fenster.
double besselI0 (double x) noexcept
{
    double sum = 1.0;
    double term = 1.0;

    for (int k = 1; k < 40; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }

    return sum;
}

/// Die Koeffizienten an den geraden Stellen eines Halbband-Tiefpasses der Länge 4k + 3
/// (gefensterter Sinc), auf Summe 1 gebracht. Die ungeraden Stellen sind null bis auf die Mitte.
std::vector<float> makeHalfbandTaps (std::size_t quarterLength)
{
    const std::size_t length = 4 * quarterLength + 3;
    const double centre = static_cast<double> (length - 1) * 0.5;
    std::vector<double> taps;
    double sum = 0.0;

    for (std::size_t n = 0; n < length; n += 2)
    {
        const double offset = static_cast<double> (n) - centre;
        const double x = std::numbers::pi * offset * 0.5;
        const double sinc = std::sin (x) / x; // offset ist hier nie null (ungerader Abstand zur Mitte)
        const double position = offset / centre;
        const double window =
            besselI0 (kaiserBeta * std::sqrt (std::max (0.0, 1.0 - position * position))) / besselI0 (kaiserBeta);
        taps.push_back (sinc * window);
        sum += sinc * window;
    }

    std::vector<float> result;

    for (const double tap : taps)
        result.push_back (static_cast<float> (tap / sum));

    return result;
}
} // namespace

void HalfbandOversampler::Stage::prepare (std::size_t quarterLength, std::size_t padSamples)
{
    taps = makeHalfbandTaps (quarterLength);
    centreDelay = quarterLength;
    upHistory.assign (taps.size(), 0.0f);
    downEven.assign (taps.size(), 0.0f);
    downOdd.assign (taps.size(), 0.0f);
    pad.assign (padSamples, 0.0f);
    reset();
}

void HalfbandOversampler::Stage::reset() noexcept
{
    std::ranges::fill (upHistory, 0.0f);
    std::ranges::fill (downEven, 0.0f);
    std::ranges::fill (downOdd, 0.0f);
    std::ranges::fill (pad, 0.0f);
    upIndex = 0;
    downIndex = 0;
    padIndex = 0;
}

void HalfbandOversampler::Stage::up (std::span<const float> input, std::span<float> output) noexcept
{
    const std::size_t size = taps.size();

    for (std::size_t m = 0; m < input.size(); ++m)
    {
        upHistory[upIndex] = input[m];

        // Gerade Ausgänge: die Koeffizienten an den geraden Stellen über die letzten Eingänge.
        float even = 0.0f;
        std::size_t read = upIndex;

        for (std::size_t i = 0; i < size; ++i)
        {
            even += taps[i] * upHistory[read];
            read = read == 0 ? size - 1 : read - 1;
        }

        // Ungerade Ausgänge: nur der mittlere Koeffizient, also der verzögerte Eingang selbst.
        const std::size_t centre = (upIndex + size - centreDelay) % size;

        output[2 * m] = even;
        output[2 * m + 1] = upHistory[centre];
        upIndex = upIndex + 1 == size ? 0 : upIndex + 1;
    }
}

void HalfbandOversampler::Stage::down (std::span<const float> input, std::span<float> output) noexcept
{
    const std::size_t size = taps.size();

    for (std::size_t m = 0; m < output.size(); ++m)
    {
        downEven[downIndex] = input[2 * m];
        downOdd[downIndex] = input[2 * m + 1];

        float sum = 0.0f;
        std::size_t read = downIndex;

        for (std::size_t i = 0; i < size; ++i)
        {
            sum += taps[i] * downEven[read];
            read = read == 0 ? size - 1 : read - 1;
        }

        const std::size_t centre = (downIndex + size - centreDelay - 1) % size;
        float result = 0.5f * (sum + downOdd[centre]);

        if (! pad.empty())
        {
            const float delayed = pad[padIndex];
            pad[padIndex] = result;
            padIndex = padIndex + 1 == pad.size() ? 0 : padIndex + 1;
            result = delayed;
        }

        output[m] = result;
        downIndex = downIndex + 1 == size ? 0 : downIndex + 1;
    }
}

void HalfbandOversampler::prepare (int newFactor, std::size_t maxBlockSize)
{
    assert (newFactor == 1 || newFactor == 2 || newFactor == 4 || newFactor == 8);
    factor = newFactor;

    const std::size_t stageCount = factor == 8 ? 3 : factor == 4 ? 2 : factor == 2 ? 1 : 0;
    stages.assign (stageCount, Stage {});
    buffers.assign (stageCount, {});
    latencySamples = 0;

    for (std::size_t s = 0; s < stageCount; ++s)
    {
        // Hin und zurück verzögert eine Stufe um 2k + 1 Samples ihrer niedrigen Rate. Diese Rate ist
        // das 2^s-Fache der Grundrate: auffüllen, bis die Laufzeit dort eine ganze Zahl ist.
        const std::size_t rateFactor = std::size_t { 1 } << s;
        const std::size_t roundTrip = 2 * quarterLengths[s] + 1;
        const std::size_t padSamples = (rateFactor - roundTrip % rateFactor) % rateFactor;

        stages[s].prepare (quarterLengths[s], padSamples);
        buffers[s].assign (maxBlockSize * rateFactor * 2, 0.0f);
        latencySamples += (roundTrip + padSamples) / rateFactor;
    }

    if (stageCount == 0)
        buffers.assign (1, std::vector<float> (maxBlockSize, 0.0f)); // Faktor 1: nur durchreichen

    currentSize = 0;
}

void HalfbandOversampler::reset() noexcept
{
    for (Stage& stage : stages)
        stage.reset();
}

std::span<float> HalfbandOversampler::upsample (std::span<const float> input) noexcept
{
    currentSize = input.size();

    if (stages.empty())
    {
        assert (input.size() <= buffers[0].size());
        std::ranges::copy (input, buffers[0].begin());
        return { buffers[0].data(), input.size() };
    }

    assert (input.size() * 2 <= buffers[0].size());
    std::span<const float> source = input;

    for (std::size_t s = 0; s < stages.size(); ++s)
    {
        const std::span<float> target { buffers[s].data(), source.size() * 2 };
        stages[s].up (source, target);
        source = target;
    }

    return { buffers.back().data(), source.size() };
}

void HalfbandOversampler::downsample (std::span<float> output) noexcept
{
    assert (output.size() == currentSize);

    if (stages.empty())
    {
        std::copy_n (buffers[0].begin(), currentSize, output.begin());
        return;
    }

    for (std::size_t s = stages.size(); s-- > 0;)
    {
        const std::size_t lowSize = currentSize << s;
        const std::span<const float> source { buffers[s].data(), lowSize * 2 };
        const std::span<float> target = s == 0 ? output : std::span<float> { buffers[s - 1].data(), lowSize };
        stages[s].down (source, target);
    }
}

} // namespace fk::dsp::nonlinear
