#pragma once

#include "fk/dsp/delay/DelayLine.h"
#include "fk/dsp/dynamics/EnvelopeFollower.h"
#include "fk/dsp/dynamics/GainComputer.h"
#include "fk/dsp/filters/Biquad.h"

#include <array>
#include <span>

namespace fk::dsp::dynamics
{

/// Stereo-Kompressor (Feed-Forward, Spitzenwert-Detektor, stereo gekoppelt):
/// Beide Kanäle werden mit derselben Absenkung bearbeitet, damit das Stereobild stabil bleibt.
///
/// Aufbau: Pegel des lauteren Kanals in dB → GainComputer (Kennlinie) → EnvelopeFollower
/// (Attack/Release auf der Absenkung) → Verstärkung anwenden, Makeup dazu.
///
/// Zusätze:
/// - Hochpass im Messweg: Der Detektor hört die Bässe nicht mehr, eine Bassdrum drückt dann nicht
///   die ganze Mischung herunter. Das Signal selbst bleibt ungefiltert.
/// - Vorausschau: Das Signal wird verzögert, der Detektor nicht. Die Absenkung beginnt vor dem
///   Einschwinger, auch schnelle Spitzen werden erfasst. Kostet Latenz (getLatencySamples).
/// - Mix: mischt das unbearbeitete Signal dazu (Parallelkompression), zeitgleich mit dem bearbeiteten.
/// - Auto-Makeup: gleicht die Absenkung aus, die die Kennlinie bei Vollaussteuerung macht, zur Hälfte.
///
/// Echtzeit: process() allokiert nicht (CODING_GUIDELINES.md §8).
class Compressor final
{
public:
    /// maxLookaheadMs reserviert Speicher für die Vorausschau; 0 = keine.
    void prepare (double sampleRate, double maxLookaheadMs = 0.0);
    void reset() noexcept;

    void setThresholdDb (float thresholdDb) noexcept;
    void setRatio (float ratio) noexcept;
    void setKneeDb (float kneeDb) noexcept;
    void setAttackMs (double attackMs) noexcept;
    void setReleaseMs (double releaseMs) noexcept;
    void setMakeupGainDb (float makeupDb) noexcept;
    void setAutoMakeup (bool shouldCompensate) noexcept;

    /// Grenzfrequenz des Hochpasses im Messweg; unter 20 Hz ist er aus.
    void setDetectorHighPassHz (float frequencyHz) noexcept;

    /// Vorausschau in Samples, höchstens so viel wie in prepare() reserviert.
    void setLookaheadSamples (std::size_t samples) noexcept;

    /// 0 = nur unbearbeitet, 1 = nur komprimiert.
    void setMix (float newMix) noexcept;

    /// Zusätzliche Verstärkung durch Auto-Makeup in dB (0, wenn aus). Für die Kennlinienanzeige.
    [[nodiscard]] float getAutoMakeupDb() const noexcept;

    [[nodiscard]] std::size_t getLatencySamples() const noexcept;

    /// Bearbeitet beide Kanäle an Ort und Stelle. Beide Puffer müssen gleich lang sein.
    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Wie oben, aber der Pegel wird an detectLeft/detectRight gemessen (Sidechain): Eine Bassdrum
    /// auf der Sidechain duckt den Bass, ohne dass die Bassdrum selbst im Signal ist.
    void process (std::span<float> left,
                  std::span<float> right,
                  std::span<const float> detectLeft,
                  std::span<const float> detectRight) noexcept;

    /// Aktuelle Absenkung in dB (≤ 0), z. B. für eine Anzeige. Nach process() lesen.
    [[nodiscard]] float getCurrentGainReductionDb() const noexcept;

private:
    GainComputer gainComputer;
    EnvelopeFollower envelope;
    std::array<filters::Biquad<float>, 2> detectorFilters;
    std::array<delay::DelayLine, 2> lookaheadDelays;
    double currentSampleRate = 44100.0;
    std::size_t maxLookaheadSamples = 0;
    std::size_t lookaheadSamples = 0;
    float detectorHighPassHz = 0.0f;
    float makeupDb = 0.0f;
    float mix = 1.0f;
    float currentReductionDb = 0.0f;
    bool autoMakeup = false;
};

} // namespace fk::dsp::dynamics
