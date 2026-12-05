#include "fk/dsp/filters/GraphicEq.h"

#include <algorithm>

namespace fk::dsp::filters
{

namespace
{
constexpr std::array<float, 10> octaveCentres { 31.5f,   63.0f,   125.0f,  250.0f,  500.0f,
                                                1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f };
constexpr std::array<float, 30> thirdOctaveCentres { 25.0f,   31.5f,   40.0f,    50.0f,    63.0f,    80.0f,
                                                     100.0f,  125.0f,  160.0f,   200.0f,   250.0f,   315.0f,
                                                     400.0f,  500.0f,  630.0f,   800.0f,   1000.0f,  1250.0f,
                                                     1600.0f, 2000.0f, 2500.0f,  3150.0f,  4000.0f,  5000.0f,
                                                     6300.0f, 8000.0f, 10000.0f, 12500.0f, 16000.0f, 20000.0f };
constexpr double octaveQ = 1.41;
constexpr double thirdOctaveQ = 4.32;
} // namespace

float GraphicEq::centreFrequency (std::size_t bandCount, std::size_t band) noexcept
{
    if (bandCount <= octaveCentres.size())
        return octaveCentres[std::min (band, octaveCentres.size() - 1)];

    return thirdOctaveCentres[std::min (band, thirdOctaveCentres.size() - 1)];
}

void GraphicEq::prepare (double sampleRate, std::size_t newBandCount) noexcept
{
    assert (sampleRate > 0.0 && (newBandCount == 10 || newBandCount == 30));
    currentSampleRate = sampleRate;
    bandCount = newBandCount;

    for (std::size_t band = 0; band < bandCount; ++band)
        for (Filter& filter : filters[band])
            filter.setCoefficients (coefficientsFor (band));

    reset();
}

void GraphicEq::reset() noexcept
{
    for (auto& band : filters)
        for (Filter& filter : band)
            filter.reset();
}

GraphicEq::Filter::Coefficients GraphicEq::coefficientsFor (std::size_t band) const noexcept
{
    // Bänder nahe der halben Abtastrate (20 kHz bei 44,1 kHz) rücken knapp darunter.
    const double frequency =
        std::min (static_cast<double> (centreFrequency (bandCount, band)), currentSampleRate * 0.45);
    return Filter::makeCoefficients (FilterType::peak,
                                     currentSampleRate,
                                     frequency,
                                     bandCount == 10 ? octaveQ : thirdOctaveQ,
                                     static_cast<double> (gains[band]));
}

void GraphicEq::setGainDb (std::size_t band, float gainDb) noexcept
{
    assert (band < maxBands);

    if (gains[band] == gainDb)
        return;

    // Ein Band, das aus der Mitte kommt, beginnt ohne alten Filterzustand.
    if (gains[band] == 0.0f)
        for (Filter& filter : filters[band])
            filter.reset();

    gains[band] = gainDb;

    if (band < bandCount)
        for (Filter& filter : filters[band])
            filter.setCoefficients (coefficientsFor (band));
}

void GraphicEq::process (std::span<float> left, std::span<float> right) noexcept
{
    assert (left.size() == right.size());

    for (std::size_t band = 0; band < bandCount; ++band)
    {
        if (gains[band] == 0.0f)
            continue;

        filters[band][0].process (left);
        filters[band][1].process (right);
    }
}

double GraphicEq::magnitudeDb (double frequencyHz) const noexcept
{
    const double hz = std::clamp (frequencyHz, 1.0, currentSampleRate * 0.49);
    double total = 0.0;

    for (std::size_t band = 0; band < bandCount; ++band)
        if (gains[band] != 0.0f)
            total += Filter::magnitudeDb (coefficientsFor (band), hz, currentSampleRate);

    return total;
}

} // namespace fk::dsp::filters
