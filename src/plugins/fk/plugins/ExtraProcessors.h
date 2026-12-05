#pragma once

#include "fk/dsp/dynamics/Compressor.h"
#include "fk/dsp/dynamics/Expander.h"
#include "fk/dsp/dynamics/Limiter.h"
#include "fk/dsp/dynamics/NoiseGate.h"
#include "fk/dsp/filters/DynamicEq.h"
#include "fk/dsp/filters/ParametricEq.h"
#include "fk/dsp/generators/SignalGenerator.h"
#include "fk/dsp/modulation/RotarySpeaker.h"
#include "fk/dsp/nonlinear/TubeStage.h"
#include "fk/dsp/pitch/PitchShifter.h"
#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/analysis/SpectrumAnalyser.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <vector>

namespace fk::plugins
{

/// Dritte Welle der Standard-Plugins: je eine dünne Hülle um den DSP-Kern.

/// FK Expander: macht Leises leiser, sanfter als ein Gate (dsp::dynamics::Expander). Sidechain.
class ExpanderProcessor final : public InternalPlugin
{
public:
    ExpanderProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    [[nodiscard]] float getGainReductionDb() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& thresholdDb;
    std::atomic<float>& ratio;
    std::atomic<float>& rangeDb;
    std::atomic<float>& attackMs;
    std::atomic<float>& releaseMs;
    std::atomic<float>& externalSidechain;
    dsp::dynamics::Expander expander;
    std::atomic<float> gainReductionDb = 0.0f;
};

/// FK Dynamic EQ: vier Bänder, deren Gain vom Pegel im Band abhängt (dsp::filters::DynamicEq).
class DynamicEqProcessor final : public InternalPlugin
{
public:
    DynamicEqProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// Dynamischer Anteil eines Bandes in dB (negativ = senkt gerade ab).
    [[nodiscard]] float getDynamicGainDb (std::size_t band) const noexcept;

private:
    static constexpr std::size_t numBands = dsp::filters::DynamicEq::numBands;

    struct BandParameters
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* frequencyHz = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* gainDb = nullptr;
        std::atomic<float>* thresholdDb = nullptr;
        std::atomic<float>* rangeDb = nullptr;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::array<BandParameters, numBands> bandParameters;
    dsp::filters::DynamicEq equaliser;
    std::array<std::atomic<float>, numBands> dynamicGainDb {};
    analysis::SpectrumAnalyser spectrumAnalyser; ///< Ausgang, für die Grafik
};

/// FK Rotary: rotierender Lautsprecher mit Horn und Trommel (dsp::modulation::RotarySpeaker).
class RotaryProcessor final : public InternalPlugin
{
public:
    RotaryProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& speed;
    std::atomic<float>& driveDb;
    std::atomic<float>& depth;
    std::atomic<float>& balance;
    std::atomic<float>& width;
    std::atomic<float>& mix;
    dsp::modulation::RotarySpeaker rotary;
    std::atomic<float> hornRateHz = 0.0f;
};

/// FK Pitch Shifter: Tonhöhe in Echtzeit verschieben (dsp::pitch::PitchShifter).
class PitchShifterProcessor final : public InternalPlugin
{
public:
    PitchShifterProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& semitones;
    std::atomic<float>& cents;
    std::atomic<float>& grainMs;
    std::atomic<float>& feedback;
    std::atomic<float>& mix;
    dsp::pitch::PitchShifter shifter;
};

/// FK Test Generator: Sinus, weißes und rosa Rauschen, Sweep (dsp::generators::SignalGenerator).
/// Ersetzt das Eingangssignal, solange er eingeschaltet ist.
class TestGeneratorProcessor final : public InternalPlugin
{
public:
    TestGeneratorProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& enabled;
    std::atomic<float>& type;
    std::atomic<float>& frequencyHz;
    std::atomic<float>& levelDb;
    std::atomic<float>& sweepSeconds;
    dsp::generators::SignalGenerator generator;
};

/// FK Channel Strip: Gate → Kompressor → EQ (Hochpass und vier Bänder) → Röhrensättigung →
/// Limiter in einem Plugin, jede Stufe einzeln schaltbar. Aus den Kernen der Einzel-Plugins
/// zusammengesetzt. Der Limiter schaut 5 ms voraus; diese Latenz wird immer gemeldet, damit sie
/// sich beim Ein- und Ausschalten des Limiters nicht ändert.
class ChannelStripProcessor final : public InternalPlugin
{
public:
    ChannelStripProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    [[nodiscard]] float getCompressorReductionDb() const noexcept;
    [[nodiscard]] float getLimiterReductionDb() const noexcept;

private:
    static constexpr double lookaheadMs = 5.0;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    [[nodiscard]] float value (std::size_t index) const noexcept;

    std::vector<std::atomic<float>*> values; ///< alle Parameter als Atomics, in der Reihenfolge des Layouts

    dsp::dynamics::NoiseGate gateLeft;
    dsp::dynamics::NoiseGate gateRight;
    dsp::dynamics::Compressor compressor;
    dsp::filters::ParametricEq equaliser;
    std::array<dsp::nonlinear::TubeStage, 2> tubes;
    dsp::dynamics::Limiter limiter;
    std::vector<float> detector;
    std::atomic<float> compressorReductionDb = 0.0f;
    std::atomic<float> limiterReductionDb = 0.0f;
    analysis::SpectrumAnalyser spectrumAnalyser; ///< Ausgang, für die Grafik
};

/// FK Convolution Reverb: Faltungshall mit einer Impulsantwort aus einer Audiodatei (der Klang
/// eines echten Raums oder Geräts). Rechnet juce::dsp::Convolution (partitionierte FFT-Faltung
/// ohne Latenz). Die Datei steht als Eigenschaft im Zustand und wird mit dem Projekt wieder geladen.
/// Ohne Datei läuft das Signal unverändert durch.
class ConvolutionReverbProcessor final : public InternalPlugin
{
public:
    ConvolutionReverbProcessor();
    ~ConvolutionReverbProcessor() override;
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    double getTailLengthSeconds() const override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /// Lädt eine Impulsantwort (WAV, AIFF, FLAC). false, wenn die Datei nicht lesbar ist.
    bool loadImpulseResponse (const juce::File& file);
    [[nodiscard]] juce::File getImpulseResponseFile() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void chooseFile();
    [[nodiscard]] juce::String getStatusText() const;

    std::atomic<float>& preDelayMs;
    std::atomic<float>& lowCutHz;
    std::atomic<float>& highCutHz;
    std::atomic<float>& mix;

    juce::dsp::Convolution convolution;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> preDelay { 48000 };
    juce::dsp::IIR::Filter<float> lowCutLeft, lowCutRight, highCutLeft, highCutRight;
    juce::AudioBuffer<float> wet;
    double currentSampleRate = 0.0;
    float lastLowCut = -1.0f;
    float lastHighCut = -1.0f;
    std::atomic<bool> hasImpulse = false;
    std::atomic<double> impulseSeconds = 0.0;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE (ConvolutionReverbProcessor)
};

} // namespace fk::plugins
