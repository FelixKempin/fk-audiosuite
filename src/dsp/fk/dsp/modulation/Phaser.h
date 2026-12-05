#pragma once

#include "fk/dsp/modulation/Lfo.h"

#include <array>
#include <span>

namespace fk::dsp::modulation
{

/// Phaser, stereo: eine Kette von Allpässen, deren Frequenz langsam auf und ab wandert.
///
/// Ein Allpass lässt alle Frequenzen gleich laut durch, dreht aber ihre Phase, um so mehr, je
/// näher sie an seiner Frequenz liegen. Mischt man die Kette mit dem Original, löschen sich die
/// Frequenzen aus, die genau gegenphasig herauskommen: je zwei Stufen eine Kerbe. Wandert die
/// Frequenz, wandern die Kerben: das typische Rauschen. Rückkopplung macht sie schärfer.
/// Anders als beim Flanger liegen die Kerben nicht in gleichen Abständen: weicher, "wässriger".
///
/// Die Koeffizienten werden alle 16 Samples neu gerechnet (ein Tangens je Kanal).
/// Echtzeit: allokiert nie.
class Phaser final
{
public:
    static constexpr std::size_t maxStages = 12;

    struct Settings
    {
        int stages = 6; ///< 2 bis 12, gerade
        float centreHz = 800.0f;
        float depth = 0.7f; ///< 0 bis 1: Hub bis ±2 Oktaven
        float rateHz = 0.4f;
        float feedback = 0.3f;     ///< 0 bis 0,95
        float stereoPhase = 0.25f; ///< Versatz des rechten Kanals in Perioden
        float mix = 0.5f;
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const Settings& settings) noexcept;
    void process (std::span<float> left, std::span<float> right) noexcept;

private:
    struct Channel
    {
        std::array<float, maxStages> inputs {};
        std::array<float, maxStages> outputs {};
        float coefficient = 0.0f;
        float last = 0.0f;
    };

    double sampleRate = 48000.0;
    Settings current;
    Lfo lfo;
    std::array<Channel, 2> channels;
    int untilUpdate = 0;
};

} // namespace fk::dsp::modulation
