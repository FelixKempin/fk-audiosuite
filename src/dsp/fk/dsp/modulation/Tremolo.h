#pragma once

#include "fk/dsp/modulation/Lfo.h"

#include <span>

namespace fk::dsp::modulation
{

/// Tremolo und Auto-Pan, stereo: Die Lautstärke schwankt im Takt einer langsamen Schwingung.
///
/// Schwanken beide Kanäle gleich, ist es ein Tremolo. Schwankt der rechte gegenläufig
/// (stereoPhase 0,5), wandert das Signal zwischen links und rechts: Auto-Pan. Die Form bestimmt
/// den Charakter: Sinus weich, Dreieck gleichmäßig, Rechteck zerhackt (Kanten über 2 ms
/// geglättet, damit es nicht knackt).
///
/// Echtzeit: allokiert nie.
class Tremolo final
{
public:
    struct Settings
    {
        Lfo::Shape shape = Lfo::Shape::sine;
        float rateHz = 5.0f;
        float depth = 0.6f;       ///< 0 bis 1: 1 = bis zur Stille
        float stereoPhase = 0.0f; ///< 0 = Tremolo, 0,5 = Auto-Pan
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const Settings& settings) noexcept;
    void process (std::span<float> left, std::span<float> right) noexcept;

private:
    Settings current;
    Lfo lfo;
    float smoothing = 1.0f;
    float gainLeft = 1.0f;
    float gainRight = 1.0f;
};

} // namespace fk::dsp::modulation
