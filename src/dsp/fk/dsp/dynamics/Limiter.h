#pragma once

#include "fk/dsp/analysis/TruePeakMeter.h"
#include "fk/dsp/delay/DelayLine.h"
#include "fk/dsp/dynamics/EnvelopeFollower.h"
#include "fk/dsp/dynamics/SlidingMaximum.h"

#include <span>
#include <vector>

namespace fk::dsp::dynamics
{

/// Brickwall-Limiter mit Vorausschau (Lookahead), stereo gekoppelt.
///
/// Das Signal wird um die Lookahead-Zeit verzögert; die Verstärkung wird aus dem größten
/// Spitzenwert im Vorausschau-Fenster berechnet. So kann der Limiter die Verstärkung
/// absenken, BEVOR die Spitze ankommt, und garantiert den Ceiling.
///
/// Weg der Absenkung: nötige Absenkung zur größten Spitze im Fenster → Release (hält und lässt
/// langsam los) → gleitender Mittelwert über die Vorausschau. Der Mittelwert macht aus dem
/// Sprung "ab jetzt leiser" eine Rampe, die genau dann unten ankommt, wenn die Spitze am Ausgang
/// erscheint: kein Knacken, weniger Verzerrung.
///
/// True Peak: misst statt der Samples die Welle zwischen ihnen (analysis::TruePeakMeter), damit
/// auch der Wandler hinter dem Limiter nicht übersteuert.
///
/// Auto-Release: zwei Release-Stufen gleichzeitig, eine schnelle für einzelne Spitzen und eine
/// träge, die erst bei anhaltendem Limitieren ansteigt und dann langsam loslässt. Einzelne
/// Schläge erholen sich schnell, dichtes Material pumpt nicht. Es gilt die größere Absenkung.
///
/// Meldet seine Latenz (getLatencySamples), damit der Host sie ausgleicht (PDC).
/// Echtzeit: process() allokiert nicht; prepare() reserviert alles.
class Limiter final
{
public:
    void prepare (double sampleRate, double lookaheadMs);
    void reset() noexcept;

    void setCeilingDb (float ceilingDb) noexcept;
    void setReleaseMs (double releaseMs) noexcept;
    void setTruePeak (bool shouldMeasureTruePeak) noexcept;
    void setAutoRelease (bool shouldAdapt) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

    [[nodiscard]] std::size_t getLatencySamples() const noexcept;
    [[nodiscard]] float getCurrentGainReductionDb() const noexcept;

private:
    delay::DelayLine leftDelay;
    delay::DelayLine rightDelay;
    analysis::TruePeakMeter leftTruePeak;
    analysis::TruePeakMeter rightTruePeak;
    SlidingMaximum peakWindow;
    std::vector<float> rampWindow; ///< die letzten Absenkungen für den gleitenden Mittelwert
    double rampSum = 0.0;
    std::size_t rampIndex = 0;
    std::size_t lookaheadSamples = 0;
    EnvelopeFollower releaseEnvelope;
    EnvelopeFollower slowEnvelope;
    float ceilingLinear = 1.0f;
    float currentReductionDb = 0.0f;
    bool truePeak = false;
    bool autoRelease = false;
};

} // namespace fk::dsp::dynamics
