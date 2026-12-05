#pragma once

#include "fk/dsp/delay/FractionalDelayLine.h"
#include "fk/dsp/modulation/Lfo.h"

#include <array>
#include <span>

namespace fk::dsp::modulation
{

/// Chorus und Flanger, stereo: beides ist eine kurze, langsam schwankende Verzögerung, zum
/// Original gemischt.
///
/// Chorus: Verzögerung 5 bis 30 ms, drei Stimmen je Kanal mit versetzter Schwankung, keine
/// Rückkopplung. Die schwankende Laufzeit verstimmt die Kopien leicht; zusammen mit dem Original
/// klingt es wie mehrere Spieler.
/// Flanger: Verzögerung 0,3 bis 10 ms, eine Stimme, mit Rückkopplung. Original und Kopie löschen
/// sich bei bestimmten Frequenzen aus (Kammfilter); weil die Zeit schwankt, wandern die Kerben
/// durch das Spektrum ("Düsenjet"). Rückkopplung macht die Kerben schärfer; negativ klingt hohl.
///
/// Stereo: Der rechte Kanal schwankt versetzt (stereoPhase), das macht das Signal breit.
/// Echtzeit: prepare() allokiert, process() nicht.
class Chorus final
{
public:
    struct Settings
    {
        float delayMs = 12.0f;
        float depth = 0.5f; ///< 0 bis 1: Anteil der Verzögerung, um den sie schwankt
        float rateHz = 0.8f;
        float feedback = 0.0f;     ///< −0,95 bis 0,95 (Flanger)
        float stereoPhase = 0.25f; ///< Versatz des rechten Kanals in Perioden, 0 bis 0,5
        float mix = 0.5f;
        int voices = 3; ///< 1 bis 3
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const Settings& settings) noexcept;
    void process (std::span<float> left, std::span<float> right) noexcept;

private:
    static constexpr double maxDelayMs = 40.0;

    double sampleRate = 48000.0;
    Settings current;
    Lfo lfo;
    std::array<delay::FractionalDelayLine, 2> lines;
    std::array<float, 2> lastWet {};
    float smoothedDelaySamples = 0.0f;
    float smoothing = 0.0f;
};

} // namespace fk::dsp::modulation
