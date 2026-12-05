#pragma once

#include "fk/dsp/filters/StateVariableFilter.h"
#include "fk/dsp/modulation/Lfo.h"

#include <array>
#include <span>

namespace fk::dsp::filters
{

/// Filter, dessen Eckfrequenz sich bewegt: von einer langsamen Schwingung (Sweep, Wobble) und
/// vom Pegel des Signals selbst (Auto-Wah: lauter Anschlag öffnet das Filter).
///
/// Tiefpass, Bandpass oder Hochpass mit Resonanz (StateVariableFilter, verträgt schnelle
/// Frequenzwechsel). Beide Modulationen werden in Oktaven angegeben und addiert; die Frequenz
/// wird alle 16 Samples neu gesetzt. Stereo: Der rechte Kanal kann versetzt schwingen.
///
/// Echtzeit: allokiert nie.
class AutoFilter final
{
public:
    struct Settings
    {
        StateVariableFilter::Mode mode = StateVariableFilter::Mode::lowPass;
        float cutoffHz = 1000.0f;
        float resonance = 0.4f; ///< 0 bis 1
        float lfoRateHz = 1.0f;
        float lfoOctaves = 0.0f;      ///< Hub der Schwingung, 0 bis 4 Oktaven (auf und ab)
        float envelopeOctaves = 0.0f; ///< Öffnung durch den Pegel, −4 bis +4 Oktaven bei Vollaussteuerung
        float stereoPhase = 0.0f;     ///< Versatz des rechten Kanals in Perioden
        float mix = 1.0f;
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const Settings& settings) noexcept;
    void process (std::span<float> left, std::span<float> right) noexcept;

private:
    double sampleRate = 48000.0;
    Settings current;
    modulation::Lfo lfo;
    std::array<StateVariableFilter, 2> filters;
    float envelope = 0.0f;
    float attack = 0.0f;
    float release = 0.0f;
    int untilUpdate = 0;
};

} // namespace fk::dsp::filters
