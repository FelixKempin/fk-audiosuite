#pragma once

#include "fk/dsp/delay/DelayLine.h"
#include "fk/dsp/dynamics/EnvelopeFollower.h"
#include "fk/dsp/dynamics/GainComputer.h"
#include "fk/dsp/filters/Biquad.h"
#include "fk/dsp/nonlinear/HalfbandOversampler.h"
#include "fk/dsp/nonlinear/TubeStage.h"

#include <array>
#include <span>
#include <vector>

namespace fk::dsp::dynamics
{

/// Röhrenkompressor: regelt träge und musikalisch und färbt mit einer Röhrenstufe.
///
/// Unterschiede zum digitalen Compressor:
/// - Der Detektor misst die Leistung über einige Millisekunden (Effektivwert) statt der Spitze:
///   Er reagiert auf Lautheit, einzelne Spitzen rutschen durch.
/// - Das Knie ist breit und fest (12 dB): Die Kompression setzt unmerklich ein.
/// - Das Release hängt vom Programm ab: Eine zweite, träge Stufe steigt nur bei anhaltender
///   Kompression und lässt dann fünfmal langsamer los. Kurze Spitzen erholen sich schnell,
///   laute Passagen werden ruhig gehalten.
/// - Hinter der Regelung sitzt eine Röhrenstufe (nonlinear::TubeStage, zweifach überabgetastet).
///   Drive bestimmt, wie heiß sie angefahren wird; der Pegel bei kleinem Signal bleibt gleich.
///
/// Die Röhrenstufe kostet Latenz (getLatencySamples); der unbearbeitete Anteil für Mix wird
/// gleich lang verzögert.
///
/// Echtzeit: prepare() allokiert, process() nicht.
class TubeCompressor final
{
public:
    void prepare (double sampleRate, std::size_t maxBlockSize);
    void reset() noexcept;

    void setThresholdDb (float thresholdDb) noexcept;
    void setRatio (float ratio) noexcept;
    void setAttackMs (double attackMs) noexcept;
    void setReleaseMs (double releaseMs) noexcept;
    void setDriveDb (float driveDb) noexcept;

    /// Arbeitspunkt der Röhre, −1 (weich, mehr zweiter Oberton) bis +1 (härter).
    void setCharacter (float character) noexcept;
    void setOutputDb (float outputDb) noexcept;
    void setMix (float newMix) noexcept;

    /// Hochpass im Messweg; unter 20 Hz aus.
    void setDetectorHighPassHz (float frequencyHz) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;
    void process (std::span<float> left,
                  std::span<float> right,
                  std::span<const float> detectLeft,
                  std::span<const float> detectRight) noexcept;

    [[nodiscard]] std::size_t getLatencySamples() const noexcept;
    [[nodiscard]] float getCurrentGainReductionDb() const noexcept;

    /// Statische Kennlinie der Regelung (ohne Röhre): Absenkung in dB (≤ 0) zum Eingangspegel.
    [[nodiscard]] float computeGainReductionDb (float inputLevelDb) const noexcept;

private:
    void processChunk (std::span<float> left,
                       std::span<float> right,
                       std::span<const float> detectLeft,
                       std::span<const float> detectRight) noexcept;

    struct Channel
    {
        nonlinear::HalfbandOversampler oversampler;
        nonlinear::TubeStage tube;
        delay::DelayLine dryDelay;
        filters::Biquad<float> detectorFilter;
        std::vector<float> dry;
    };

    std::array<Channel, 2> channels;
    GainComputer gainComputer;
    EnvelopeFollower fastEnvelope;
    EnvelopeFollower slowEnvelope;
    double currentSampleRate = 44100.0;
    std::size_t maxBlockSize = 0;
    float power = 0.0f; ///< geglättete Leistung des Messsignals
    float powerCoefficient = 0.0f;
    float detectorHighPassHz = 0.0f;
    float driveLinear = 1.0f;
    float outputLinear = 1.0f;
    float mix = 1.0f;
    float currentReductionDb = 0.0f;
};

} // namespace fk::dsp::dynamics
