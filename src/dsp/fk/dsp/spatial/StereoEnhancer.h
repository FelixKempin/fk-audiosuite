#pragma once

#include "fk/dsp/delay/DelayLine.h"
#include "fk/dsp/filters/Biquad.h"

#include <span>

namespace fk::dsp::spatial
{

/// Stereo-Werkzeug: Breite, Bass zur Mitte, künstliche Breite für schmale Quellen, Korrelation.
///
/// Gerechnet wird in Mitte und Seite: Mitte = (L + R) / 2 ist, was beide Lautsprecher gemeinsam
/// haben; Seite = (L − R) / 2 ist der Unterschied, also die Breite.
/// - Width skaliert die Seite: 0 = mono, 1 = unverändert, 2 = doppelt so breit.
/// - Bass Mono nimmt die Seite unterhalb einer Frequenz heraus (Hochpass auf der Seite): Der Bass
///   kommt aus der Mitte, das hält ihn auf jeder Anlage druckvoll.
/// - Enhance erzeugt Breite, wo keine ist: Die Mitte wird um einige Millisekunden verzögert, von
///   Bässen befreit und zur Seite addiert. Weil das nur die Seite ändert, verschwindet es beim
///   Zusammenlegen auf Mono vollständig: Das Monosignal bleibt das Original.
///
/// Korrelation: +1 = beide Kanäle gleich (mono), 0 = unabhängig (breit), −1 = gegenphasig
/// (löscht sich in Mono aus). Gemessen am Ausgang, über etwa 300 ms geglättet.
///
/// Echtzeit: prepare() allokiert, process() nicht.
class StereoEnhancer final
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    void setWidth (float width) noexcept;            ///< 0 bis 2
    void setBassMonoHz (float frequencyHz) noexcept; ///< unter 20 Hz aus
    void setEnhance (float amount) noexcept;         ///< 0 bis 1

    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Korrelation am Ausgang, −1 bis +1 (0 bei Stille).
    [[nodiscard]] float getCorrelation() const noexcept;

private:
    double currentSampleRate = 48000.0;
    float width = 1.0f;
    float bassMonoHz = 0.0f;
    float enhance = 0.0f;
    filters::Biquad<float> sideHighPass;
    filters::Biquad<float> enhanceHighPass;
    delay::DelayLine enhanceDelay;
    std::size_t enhanceDelaySamples = 0;
    float meterCoefficient = 0.0f;
    float sumLeftRight = 0.0f;
    float sumLeftLeft = 0.0f;
    float sumRightRight = 0.0f;
};

} // namespace fk::dsp::spatial
