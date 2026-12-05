#pragma once

#include "fk/dsp/analysis/LoudnessMeter.h"
#include "fk/dsp/analysis/PitchTracker.h"
#include "fk/dsp/dynamics/DeEsser.h"
#include "fk/dsp/dynamics/TransientShaper.h"
#include "fk/dsp/nonlinear/TapeSaturation.h"
#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/analysis/SpectrumAnalyser.h"
#include "fk/plugins/ui/Scenes.h"

#include <vector>

namespace fk::plugins
{

/// Weitere Standard-Effekte und Werkzeuge der DAW: je eine dünne Hülle um den DSP-Kern.
/// Mehrere Klassen in einer Datei, weil jede nur Parameter an ihren Kern weiterreicht.

/// FK De-Esser: senkt Zischlaute im oberen Teil des Signals (dsp::dynamics::DeEsser).
class DeEsserProcessor final : public InternalPlugin
{
public:
    DeEsserProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    [[nodiscard]] float getGainReductionDb() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& frequencyHz;
    std::atomic<float>& thresholdDb;
    std::atomic<float>& rangeDb;
    std::atomic<float>& listen;
    dsp::dynamics::DeEsser deEsser;
    std::atomic<float> gainReductionDb = 0.0f;
    ui::LevelProbe inputProbe; ///< Eingangspegel für die Grafik
};

/// FK Transient Shaper: Anschlag und Ausklang getrennt formen (dsp::dynamics::TransientShaper).
class TransientShaperProcessor final : public InternalPlugin
{
public:
    TransientShaperProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& attack;
    std::atomic<float>& sustain;
    std::atomic<float>& outputDb;
    dsp::dynamics::TransientShaper shaper;
};

/// FK Tape: Bandsättigung mit Head Bump und Höhenverlust (dsp::nonlinear::TapeSaturation).
/// Feste Latenz (vierfaches Oversampling), dem Host gemeldet.
class TapeProcessor final : public InternalPlugin
{
public:
    TapeProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& driveDb;
    std::atomic<float>& bias;
    std::atomic<float>& bumpDb;
    std::atomic<float>& toneHz;
    std::atomic<float>& outputDb;
    std::atomic<float>& mix;
    dsp::nonlinear::TapeSaturation tape;
    bool prepared = false;
};

/// FK Tuner: Stimmgerät (dsp::analysis::PitchTracker). Das Signal läuft unverändert durch oder
/// wird stummgeschaltet (leise stimmen auf der Bühne).
class TunerProcessor final : public InternalPlugin
{
public:
    /// Was das Stimmgerät gerade zeigt.
    struct Reading
    {
        bool hasNote = false;
        juce::String name;  ///< z. B. "A2"
        float cents = 0.0f; ///< Abweichung von der Note, −50 bis +50
        float frequencyHz = 0.0f;
    };

    TunerProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// Aktuelle Anzeige (Message-Thread).
    [[nodiscard]] Reading getReading() const;

    /// Note und Abweichung zu einer Frequenz bei gegebenem Kammerton.
    [[nodiscard]] static Reading readingFor (float frequencyHz, float referenceHz);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& referenceHz;
    std::atomic<float>& mute;
    dsp::analysis::PitchTracker tracker;
    std::vector<float> mono;
    std::atomic<float> detectedHz = 0.0f;
};

/// FK Meter: Spektrum, Lautheit (Momentary, Short-Term, Integrated in LUFS), True Peak und
/// Korrelation. Verändert das Signal nicht.
class MeterProcessor final : public InternalPlugin
{
public:
    MeterProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    [[nodiscard]] float getMomentaryLufs() const noexcept;
    [[nodiscard]] float getShortTermLufs() const noexcept;
    [[nodiscard]] float getIntegratedLufs() const noexcept;
    [[nodiscard]] float getTruePeakDb() const noexcept;
    [[nodiscard]] float getCorrelation() const noexcept;

    /// Beginnt die Messung von Integrated und True Peak neu (aus jedem Thread).
    void resetMeasurement() noexcept;

private:
    dsp::analysis::LoudnessMeter loudness;
    analysis::SpectrumAnalyser spectrum;
    std::atomic<bool> resetRequested = false;
    std::atomic<float> momentary = dsp::analysis::LoudnessMeter::silenceLufs;
    std::atomic<float> shortTerm = dsp::analysis::LoudnessMeter::silenceLufs;
    std::atomic<float> integrated = dsp::analysis::LoudnessMeter::silenceLufs;
    std::atomic<float> truePeak = dsp::analysis::LoudnessMeter::silenceLufs;
    std::atomic<float> correlation = 0.0f;
    float meterCoefficient = 0.0f;
    float sumLeftRight = 0.0f;
    float sumLeftLeft = 0.0f;
    float sumRightRight = 0.0f;
};

} // namespace fk::plugins
