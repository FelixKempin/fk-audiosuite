#include "fk/dsp/filters/ParametricEq.h"

#include <algorithm>

namespace fk::dsp::filters
{

namespace
{
/// Güten der Biquad-Stufen eines Butterworth-Filters der Ordnung 2, 4 und 8.
constexpr std::array<double, 1> butterworth2 { 0.70710678 };
constexpr std::array<double, 2> butterworth4 { 0.54119610, 1.30656296 };
constexpr std::array<double, 4> butterworth8 { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };

std::span<const double> stageQs (int slopeDb) noexcept
{
    if (slopeDb >= 48)
        return butterworth8;

    if (slopeDb >= 24)
        return butterworth4;

    return butterworth2;
}

double limitFrequency (float frequencyHz, double sampleRate) noexcept
{
    return std::clamp (static_cast<double> (frequencyHz), 10.0, sampleRate * 0.49);
}

FilterType filterTypeFor (ParametricEq::BandType type) noexcept
{
    switch (type)
    {
        case ParametricEq::BandType::lowShelf:
            return FilterType::lowShelf;
        case ParametricEq::BandType::highShelf:
            return FilterType::highShelf;
        case ParametricEq::BandType::notch:
            return FilterType::notch;
        case ParametricEq::BandType::bell:
            break;
    }

    return FilterType::peak;
}

/// Ein Band ohne Wirkung: ausgeschaltet oder 0 dB (die Kerbe wirkt immer).
bool isActive (const ParametricEq::Band& band) noexcept
{
    return band.enabled && (band.type == ParametricEq::BandType::notch || band.gainDb != 0.0f);
}

template <typename SampleType>
typename Biquad<SampleType>::Coefficients bandCoefficients (const ParametricEq::Band& band, double sampleRate) noexcept
{
    return Biquad<SampleType>::makeCoefficients (filterTypeFor (band.type),
                                                 sampleRate,
                                                 limitFrequency (band.frequencyHz, sampleRate),
                                                 std::max (0.05, static_cast<double> (band.q)),
                                                 static_cast<double> (band.gainDb));
}

double cutMagnitudeDb (const ParametricEq::Cut& cut, FilterType type, double frequencyHz, double sampleRate) noexcept
{
    if (! cut.enabled)
        return 0.0;

    double total = 0.0;

    for (const double q : stageQs (cut.slopeDb))
        total += Biquad<double>::magnitudeDb (
            Biquad<double>::makeCoefficients (type, sampleRate, limitFrequency (cut.frequencyHz, sampleRate), q),
            frequencyHz,
            sampleRate);

    return total;
}
} // namespace

void ParametricEq::prepare (double sampleRate) noexcept
{
    assert (sampleRate > 0.0);
    currentSampleRate = sampleRate;
    updateCut (highPass, settings.highPass, FilterType::highPass);
    updateCut (lowPass, settings.lowPass, FilterType::lowPass);

    for (std::size_t i = 0; i < numBands; ++i)
        updateBand (i);

    reset();
}

void ParametricEq::reset() noexcept
{
    for (CutFilter* cut : { &highPass, &lowPass })
        for (auto& stage : cut->stages)
            for (Filter& filter : stage)
                filter.reset();

    for (auto& band : bandFilters)
        for (Filter& filter : band)
            filter.reset();
}

void ParametricEq::setSettings (const Settings& newSettings) noexcept
{
    if (newSettings.highPass != settings.highPass)
    {
        settings.highPass = newSettings.highPass;
        updateCut (highPass, settings.highPass, FilterType::highPass);
    }

    if (newSettings.lowPass != settings.lowPass)
    {
        settings.lowPass = newSettings.lowPass;
        updateCut (lowPass, settings.lowPass, FilterType::lowPass);
    }

    for (std::size_t i = 0; i < numBands; ++i)
    {
        if (newSettings.bands[i] == settings.bands[i])
            continue;

        // Wechselt ein Band zwischen Stereo, Mitte und Seite, passt sein Filterzustand nicht mehr.
        const bool placementChanged = newSettings.bands[i].placement != settings.bands[i].placement;
        settings.bands[i] = newSettings.bands[i];
        updateBand (i);

        if (placementChanged)
            for (Filter& filter : bandFilters[i])
                filter.reset();
    }
}

void ParametricEq::updateCut (CutFilter& filter, const Cut& cut, FilterType type) noexcept
{
    const auto qs = stageQs (cut.slopeDb);
    const std::size_t wanted = cut.enabled ? qs.size() : 0;

    // Neu hinzukommende Stufen beginnen ohne alten Zustand.
    for (std::size_t stage = filter.stageCount; stage < wanted; ++stage)
        for (Filter& channel : filter.stages[stage])
            channel.reset();

    filter.stageCount = wanted;

    for (std::size_t stage = 0; stage < wanted; ++stage)
    {
        const auto coefficients = Filter::makeCoefficients (
            type, currentSampleRate, limitFrequency (cut.frequencyHz, currentSampleRate), qs[stage]);

        for (Filter& channel : filter.stages[stage])
            channel.setCoefficients (coefficients);
    }
}

void ParametricEq::updateBand (std::size_t index) noexcept
{
    const bool active = isActive (settings.bands[index]);

    if (active && ! bandActive[index])
        for (Filter& filter : bandFilters[index])
            filter.reset();

    bandActive[index] = active;

    if (! active)
        return;

    const auto coefficients = bandCoefficients<float> (settings.bands[index], currentSampleRate);

    for (Filter& filter : bandFilters[index])
        filter.setCoefficients (coefficients);
}

void ParametricEq::processCut (CutFilter& filter, std::span<float> left, std::span<float> right) noexcept
{
    for (std::size_t stage = 0; stage < filter.stageCount; ++stage)
    {
        filter.stages[stage][0].process (left);
        filter.stages[stage][1].process (right);
    }
}

void ParametricEq::process (std::span<float> left, std::span<float> right) noexcept
{
    assert (left.size() == right.size());
    processCut (highPass, left, right);

    for (std::size_t band = 0; band < numBands; ++band)
    {
        if (! bandActive[band])
            continue;

        auto& filters = bandFilters[band];
        const Placement placement = settings.bands[band].placement;

        if (placement == Placement::stereo)
        {
            filters[0].process (left);
            filters[1].process (right);
            continue;
        }

        // Mitte = (L + R) / 2, Seite = (L − R) / 2. Nur der gewählte Teil läuft durch das Filter.
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            float mid = 0.5f * (left[i] + right[i]);
            float side = 0.5f * (left[i] - right[i]);

            if (placement == Placement::mid)
                mid = filters[0].processSample (mid);
            else
                side = filters[0].processSample (side);

            left[i] = mid + side;
            right[i] = mid - side;
        }
    }

    processCut (lowPass, left, right);
}

double ParametricEq::magnitudeDb (const Settings& settings, double frequencyHz, double sampleRate) noexcept
{
    const double hz = std::clamp (frequencyHz, 1.0, sampleRate * 0.49);
    double total = cutMagnitudeDb (settings.highPass, FilterType::highPass, hz, sampleRate) +
                   cutMagnitudeDb (settings.lowPass, FilterType::lowPass, hz, sampleRate);

    for (const Band& band : settings.bands)
        if (isActive (band))
            total += Biquad<double>::magnitudeDb (bandCoefficients<double> (band, sampleRate), hz, sampleRate);

    return total;
}

} // namespace fk::dsp::filters
