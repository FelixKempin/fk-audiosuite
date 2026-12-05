#pragma once

#include "fk/dsp/delay/FractionalDelayLine.h"
#include "fk/dsp/filters/OnePole.h"
#include "fk/dsp/nonlinear/TubeStage.h"

#include <array>
#include <span>

namespace fk::dsp::delay
{

/// Echo im Stil eines Röhren-Bandechos, stereo.
///
/// Im Rückkopplungsweg sitzt eine Röhrenstufe (nonlinear::TubeStage): Jede Wiederholung wird
/// etwas dichter und obertonreicher, laute Echos werden zusammengedrückt statt zu übersteuern.
/// Deshalb darf die Rückkopplung über 100 % gehen: Das Echo schaukelt sich auf und bleibt bei
/// einem Pegel stehen, den die Röhre begrenzt (Selbstoszillation, wie bei den Geräten).
/// Tone ist der Tiefpass je Umlauf (das Band verliert Höhen), ein fester Hochpass hält den Bass
/// sauber. Wow & Flutter lässt die Zeit schwanken wie ein ungleichmäßig laufendes Band: langsam
/// (Wow, 0,7 Hz) und schnell (Flutter, 6 Hz), links und rechts leicht verschieden.
///
/// Die Röhrenstufe läuft ohne Oversampling: Im Rückkopplungsweg dämpft der Tiefpass ihre
/// Obertöne bei jedem Umlauf.
///
/// Gibt nur den Echo-Anteil aus. Echtzeit: prepare() allokiert, process() nicht.
class TubeDelay final
{
public:
    struct Settings
    {
        float delaySeconds = 0.375f;
        float feedback = 0.4f;   ///< 0 bis 1,1
        float driveDb = 6.0f;    ///< 0 bis 24
        float toneHz = 3500.0f;  ///< Tiefpass je Umlauf
        float wowFlutter = 0.2f; ///< 0 bis 1
    };

    static constexpr double maxDelaySeconds = 4.0;

    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const Settings& settings) noexcept;

    /// inLeft/inRight lesen, Echo nach outLeft/outRight schreiben (keine Überlappung).
    void process (std::span<const float> inLeft,
                  std::span<const float> inRight,
                  std::span<float> outLeft,
                  std::span<float> outRight) noexcept;

private:
    struct Channel
    {
        FractionalDelayLine line;
        filters::OnePole lowCut;
        filters::OnePole tone;
        nonlinear::TubeStage tube;
        double wowPhase = 0.0;
        double flutterPhase = 0.0;
    };

    double sampleRate = 48000.0;
    Settings current;
    std::array<Channel, 2> channels;
    float targetDelaySamples = 1.0f;
    float smoothedDelaySamples = 1.0f;
    float smoothing = 0.0f;
    float driveLinear = 1.0f;
    bool snapToTarget = true;
};

} // namespace fk::dsp::delay
