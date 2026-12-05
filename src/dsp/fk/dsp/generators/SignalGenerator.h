#pragma once

#include <array>
#include <span>

namespace fk::dsp::generators
{

/// Testsignale zum Einmessen und Prüfen: Sinus, weißes Rauschen, rosa Rauschen, Sinus-Sweep.
///
/// - Sinus: ein Ton fester Frequenz (Pegel einstellen, Verkabelung prüfen, 1 kHz als Bezug).
/// - Weißes Rauschen: gleiche Leistung je Hertz; klingt hell.
/// - Rosa Rauschen: gleiche Leistung je Oktave (3 dB weniger je Oktave); entspricht dem Hören und
///   ist das Signal zum Einmessen von Lautsprechern. Erzeugt aus weißem Rauschen mit einem
///   Filter aus sieben Einpol-Stufen (Paul Kellet), genau auf ±0,05 dB zwischen 10 Hz und Nyquist.
/// - Sweep: ein Sinus, der in fester Zeit von 20 Hz bis 20 kHz steigt, in jeder Oktave gleich
///   lang, und von vorn beginnt (Frequenzgang abhören, Resonanzen finden).
///
/// Beide Kanäle bekommen dasselbe Signal. Echtzeit: allokiert nie.
class SignalGenerator final
{
public:
    enum class Type
    {
        sine,
        whiteNoise,
        pinkNoise,
        sweep
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void setType (Type type) noexcept;
    void setFrequencyHz (float frequencyHz) noexcept;
    void setLevelDb (float levelDb) noexcept; ///< Spitze des Sinus bzw. Effektivwert des Rauschens
    void setSweepSeconds (float seconds) noexcept;

    /// Überschreibt beide Puffer mit dem Testsignal.
    void process (std::span<float> left, std::span<float> right) noexcept;

private:
    [[nodiscard]] float nextWhite() noexcept;

    double sampleRate = 48000.0;
    Type type = Type::sine;
    double phase = 0.0;
    double frequencyHz = 1000.0;
    double sweepPosition = 0.0; ///< 0 bis 1 über den Sweep
    double sweepSeconds = 10.0;
    float level = 0.1f;
    unsigned int randomState = 0x12345678u;
    std::array<float, 7> pinkState {};
};

} // namespace fk::dsp::generators
