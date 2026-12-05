#pragma once

#include "fk/dsp/filters/AutoFilter.h"
#include "fk/dsp/modulation/Chorus.h"
#include "fk/dsp/modulation/Phaser.h"
#include "fk/dsp/modulation/Tremolo.h"
#include "fk/dsp/nonlinear/Bitcrusher.h"
#include "fk/plugins/InternalPlugin.h"

namespace fk::plugins
{

/// Die Modulationseffekte der DAW: je eine dünne Hülle um den DSP-Kern, ohne Latenz.
/// Mehrere Klassen in einer Datei, weil jede nur Parameter an ihren Kern weiterreicht
/// (wie MidiEffectProcessors).

/// FK Chorus: drei schwebende Stimmen je Kanal (dsp::modulation::Chorus).
class ChorusProcessor final : public InternalPlugin
{
public:
    ChorusProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& rateHz;
    std::atomic<float>& depth;
    std::atomic<float>& delayMs;
    std::atomic<float>& width;
    std::atomic<float>& mix;
    dsp::modulation::Chorus chorus;
};

/// FK Flanger: kurze schwankende Verzögerung mit Rückkopplung (derselbe Kern wie der Chorus).
class FlangerProcessor final : public InternalPlugin
{
public:
    FlangerProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& rateHz;
    std::atomic<float>& depth;
    std::atomic<float>& delayMs;
    std::atomic<float>& feedback;
    std::atomic<float>& width;
    std::atomic<float>& mix;
    dsp::modulation::Chorus flanger;
};

/// FK Phaser: wandernde Allpasskette (dsp::modulation::Phaser).
class PhaserProcessor final : public InternalPlugin
{
public:
    PhaserProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& stages;
    std::atomic<float>& rateHz;
    std::atomic<float>& depth;
    std::atomic<float>& centreHz;
    std::atomic<float>& feedback;
    std::atomic<float>& width;
    std::atomic<float>& mix;
    dsp::modulation::Phaser phaser;
};

/// FK Tremolo: Lautstärke im Takt, als Auto-Pan zwischen links und rechts (dsp::modulation::Tremolo).
/// Tempo frei in Hz oder als Notenwert zum Host-Tempo.
class TremoloProcessor final : public InternalPlugin
{
public:
    TremoloProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& sync;
    std::atomic<float>& note;
    std::atomic<float>& rateHz;
    std::atomic<float>& depth;
    std::atomic<float>& shape;
    std::atomic<float>& pan;
    dsp::modulation::Tremolo tremolo;
    std::atomic<float> shownRateHz { 0.0f }; ///< tatsächliche Rate (auch bei Tempo-Sync), für die Grafik
};

/// FK Auto Filter: Filter mit Schwingung und Pegelsteuerung (dsp::filters::AutoFilter).
class AutoFilterProcessor final : public InternalPlugin
{
public:
    AutoFilterProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& type;
    std::atomic<float>& cutoffHz;
    std::atomic<float>& resonance;
    std::atomic<float>& sync;
    std::atomic<float>& note;
    std::atomic<float>& rateHz;
    std::atomic<float>& lfoDepth;
    std::atomic<float>& envelopeDepth;
    std::atomic<float>& width;
    std::atomic<float>& mix;
    dsp::filters::AutoFilter filter;
};

/// FK Bitcrusher: weniger Bits, niedrigere Abtastrate (dsp::nonlinear::Bitcrusher).
class BitcrusherProcessor final : public InternalPlugin
{
public:
    BitcrusherProcessor();
    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::atomic<float>& bits;
    std::atomic<float>& rateHz;
    std::atomic<float>& mix;
    dsp::nonlinear::Bitcrusher crusher;
};

} // namespace fk::plugins
