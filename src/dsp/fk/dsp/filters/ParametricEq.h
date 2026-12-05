#pragma once

#include "fk/dsp/filters/Biquad.h"

#include <array>
#include <cstddef>
#include <span>

namespace fk::dsp::filters
{

/// Parametrischer Equalizer, stereo: Hochpass und Tiefpass mit wählbarer Flankensteilheit, dazu
/// acht Bänder mit wählbarem Typ.
///
/// Jedes Band ist ein Biquad (Glocke, Kuhschwanz unten oder oben, Kerbe). Es wirkt wahlweise auf
/// beide Kanäle, nur auf die Mitte (L + R: was aus der Mitte kommt, Gesang, Bass, Bassdrum) oder
/// nur auf die Seite (L − R: was den Raum breit macht). Dafür wird das Signal in Mitte und Seite
/// umgerechnet, gefiltert und zurückgerechnet.
///
/// Flankensteilheit: 12 dB je Oktave ist ein Biquad; 24 und 48 dB sind zwei bzw. vier
/// hintereinander, mit den Güten eines Butterworth-Filters (kein Buckel an der Eckfrequenz).
///
/// Ein Band mit 0 dB Gain wird übersprungen: Der neutrale EQ gibt das Signal bitgleich aus.
/// Echtzeit: process() allokiert nicht. setSettings() rechnet nur für geänderte Teile neu.
class ParametricEq final
{
public:
    static constexpr std::size_t numBands = 8;

    enum class BandType
    {
        bell,
        lowShelf,
        highShelf,
        notch
    };

    enum class Placement
    {
        stereo,
        mid,
        side
    };

    struct Band
    {
        bool enabled = true;
        BandType type = BandType::bell;
        Placement placement = Placement::stereo;
        float frequencyHz = 1000.0f;
        float gainDb = 0.0f;
        float q = 0.707f;

        [[nodiscard]] bool operator== (const Band&) const = default;
    };

    /// Hochpass oder Tiefpass. slopeDb: 12, 24 oder 48.
    struct Cut
    {
        bool enabled = false;
        float frequencyHz = 80.0f;
        int slopeDb = 12;

        [[nodiscard]] bool operator== (const Cut&) const = default;
    };

    struct Settings
    {
        Cut highPass;
        Cut lowPass { .enabled = false, .frequencyHz = 18000.0f, .slopeDb = 12 };
        std::array<Band, numBands> bands;
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const Settings& newSettings) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Frequenzgang in dB zu den Einstellungen, alle aktiven Filter zusammen (Bänder auf Mitte oder
    /// Seite zählen voll mit). Für die Kurve in der Oberfläche; rechnet Koeffizienten je Aufruf.
    [[nodiscard]] static double magnitudeDb (const Settings& settings, double frequencyHz, double sampleRate) noexcept;

private:
    static constexpr std::size_t maxCutStages = 4;
    using Filter = Biquad<float>;

    struct CutFilter
    {
        std::array<std::array<Filter, 2>, maxCutStages> stages; ///< [Stufe][Kanal]
        std::size_t stageCount = 0;
    };

    void updateCut (CutFilter& filter, const Cut& cut, FilterType type) noexcept;
    void updateBand (std::size_t index) noexcept;
    static void processCut (CutFilter& filter, std::span<float> left, std::span<float> right) noexcept;

    double currentSampleRate = 48000.0;
    Settings settings;
    CutFilter highPass;
    CutFilter lowPass;
    std::array<std::array<Filter, 2>, numBands> bandFilters;
    std::array<bool, numBands> bandActive {};
};

} // namespace fk::dsp::filters
