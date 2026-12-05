#pragma once

#include "fk/dsp/delay/DelayLine.h"
#include "fk/dsp/filters/Biquad.h"
#include "fk/dsp/filters/OnePole.h"
#include "fk/dsp/nonlinear/HalfbandOversampler.h"

#include <array>
#include <span>
#include <vector>

namespace fk::dsp::nonlinear
{

/// Bandsättigung, stereo: die Färbung einer Bandmaschine für Spuren und Summen.
///
/// Drei Eigenschaften des Bands werden nachgebildet:
/// - Sättigung: Das Band nimmt nur begrenzt Magnetisierung auf. Laute Stellen werden weich
///   zusammengedrückt (tanh), Spitzen verrunden; das macht dicht und laut ohne Kompressor.
///   Bias verschiebt den Arbeitspunkt: unsymmetrisch, mehr zweiter Oberton, wärmer.
/// - Kopfspiegelresonanz (Head Bump): eine leichte Anhebung um 80 Hz, der "fette" Bass.
/// - Höhenverlust: ein Tiefpass (Tone), wie langsame Bandgeschwindigkeit.
///
/// Der Pegel bleibt bei steigendem Drive ungefähr gleich (kleine Signale werden um den halben
/// Drive zurückgenommen). Die Kennlinie läuft vierfach überabgetastet; das kostet Latenz, der
/// unbearbeitete Anteil für Mix wird gleich lang verzögert.
///
/// Echtzeit: prepare() allokiert, process() nicht.
class TapeSaturation final
{
public:
    void prepare (double sampleRate, std::size_t maxBlockSize);
    void reset() noexcept;

    void setDriveDb (float driveDb) noexcept; ///< 0 bis 24
    void setBias (float bias) noexcept;       ///< 0 bis 1
    void setBumpDb (float bumpDb) noexcept;   ///< 0 bis 6
    void setToneHz (float toneHz) noexcept;
    void setOutputDb (float outputDb) noexcept;
    void setMix (float newMix) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

    [[nodiscard]] std::size_t getLatencySamples() const noexcept;

    /// Die statische Kennlinie mit dem eingestellten Drive und Bias (für Anzeige und Tests).
    [[nodiscard]] float shape (float input) const noexcept;

private:
    struct Channel
    {
        HalfbandOversampler oversampler;
        delay::DelayLine dryDelay;
        filters::Biquad<float> bump;
        filters::OnePole tone;
        filters::OnePole dcBlocker;
        std::vector<float> dry;
    };

    void updateBump() noexcept;

    std::array<Channel, 2> channels;
    double currentSampleRate = 48000.0;
    std::size_t maxBlockSize = 0;
    float driveLinear = 1.0f;
    float compensation = 1.0f;
    float bias = 0.0f;
    float bumpDb = 2.0f;
    float outputLinear = 1.0f;
    float mix = 1.0f;
};

} // namespace fk::dsp::nonlinear
