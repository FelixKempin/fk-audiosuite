#pragma once

#include "fk/dsp/filters/Biquad.h"

#include <array>
#include <cstddef>
#include <span>

namespace fk::dsp::filters
{

/// Dynamischer Equalizer, stereo: vier Glockenbänder, deren Anhebung oder Absenkung vom Pegel im
/// Band abhängt.
///
/// Ein normaler EQ senkt eine Frequenz immer ab, auch wenn sie gerade nicht stört. Hier misst
/// jedes Band den Pegel in seinem eigenen Bereich (Bandpass mit derselben Frequenz und Güte).
/// Liegt er über dem Threshold, kommt zu der festen Einstellung (Gain) eine dynamische dazu, bis
/// zu Range: negativ zähmt nur die lauten Stellen (dröhnender Bass, scharfe Konsonanten), positiv
/// hebt sie hervor. Die volle Range ist 12 dB über dem Threshold erreicht.
///
/// Die Filterkoeffizienten werden alle 16 Samples neu gerechnet.
/// Echtzeit: allokiert nie.
class DynamicEq final
{
public:
    static constexpr std::size_t numBands = 4;

    struct Band
    {
        bool enabled = true;
        float frequencyHz = 1000.0f;
        float q = 1.5f;
        float gainDb = 0.0f; ///< feste Einstellung
        float thresholdDb = -24.0f;
        float rangeDb = 0.0f; ///< dynamischer Anteil bei lautem Band, −18 bis +18

        [[nodiscard]] bool operator== (const Band&) const = default;
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setBand (std::size_t index, const Band& band) noexcept;
    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Der dynamische Anteil eines Bandes im Moment, in dB (0 = ruht).
    [[nodiscard]] float getDynamicGainDb (std::size_t index) const noexcept;

private:
    using Filter = Biquad<float>;

    struct State
    {
        Band band;
        std::array<Filter, 2> detectors;
        std::array<Filter, 2> filters;
        float envelope = 0.0f;
        float dynamicDb = 0.0f;
        float appliedDb = 1000.0f; ///< Gain, für den die Koeffizienten gelten (1000 = noch keiner)
    };

    void updateDetector (State& state) noexcept;

    double currentSampleRate = 48000.0;
    std::array<State, numBands> states;
    float attack = 0.0f;
    float release = 0.0f;
    int untilUpdate = 0;
};

} // namespace fk::dsp::filters
