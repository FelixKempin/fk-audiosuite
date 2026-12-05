#pragma once

#include "fk/dsp/delay/FractionalDelayLine.h"
#include "fk/dsp/filters/BandSplitter.h"
#include "fk/dsp/nonlinear/TubeStage.h"

#include <array>
#include <span>

namespace fk::dsp::modulation
{

/// Rotierender Lautsprecher (Leslie), Mono-Summe rein, Stereo raus: der Orgelklang.
///
/// Im Kabinett drehen sich zwei Schallquellen: oben ein Horn für die Höhen, unten eine Trommel
/// um den Basslautsprecher. Eine Weiche bei 800 Hz teilt das Signal. Die Drehung macht dreierlei:
/// - Doppler: Kommt die Öffnung auf das Mikrofon zu, steigt die Tonhöhe, entfernt sie sich, fällt
///   sie (eine schwankende Verzögerung).
/// - Lautstärke: Zeigt die Öffnung zum Mikrofon, ist es lauter.
/// - Stereo: Zwei Mikrofone im rechten Winkel hören die Drehung versetzt.
/// Horn und Trommel drehen verschieden schnell und beschleunigen verschieden träge (das Horn ist
/// leicht, die Trommel schwer): Beim Umschalten zwischen langsam (Chorale) und schnell (Tremolo)
/// laufen sie auseinander, das macht den Reiz. Davor sitzt eine Röhrenstufe (der Verstärker).
///
/// Echtzeit: prepare() allokiert, process() nicht.
class RotarySpeaker final
{
public:
    enum class Speed
    {
        stop,
        slow,
        fast
    };

    void prepare (double sampleRate);
    void reset() noexcept;

    void setSpeed (Speed speed) noexcept;
    void setDriveDb (float driveDb) noexcept; ///< 0 bis 24
    void setDepth (float depth) noexcept;     ///< 0 bis 1: Stärke von Doppler und Lautstärkeschwankung
    void setBalance (float balance) noexcept; ///< 0 = nur Trommel, 0,5 = beides, 1 = nur Horn
    void setWidth (float width) noexcept;     ///< 0 bis 1: Winkel zwischen den Mikrofonen
    void setMix (float newMix) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Momentane Drehzahlen in Hz (für Anzeige und Tests).
    [[nodiscard]] float getHornRateHz() const noexcept;
    [[nodiscard]] float getDrumRateHz() const noexcept;

private:
    struct Rotor
    {
        delay::FractionalDelayLine line;
        double phase = 0.0;
        double rateHz = 0.0;
        double targetHz = 0.0;
        double acceleration = 0.0; ///< Anteil je Sample, mit dem die Drehzahl dem Ziel folgt
    };

    double sampleRate = 48000.0;
    filters::BandSplitter splitter;
    nonlinear::TubeStage tube;
    Rotor horn;
    Rotor drum;
    float driveLinear = 1.0f;
    float depth = 0.7f;
    float balance = 0.5f;
    float width = 1.0f;
    float mix = 1.0f;
};

} // namespace fk::dsp::modulation
