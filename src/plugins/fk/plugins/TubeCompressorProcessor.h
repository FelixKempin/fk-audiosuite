#pragma once

#include "fk/dsp/dynamics/TubeCompressor.h"
#include "fk/plugins/InternalPlugin.h"

namespace fk::plugins
{

/// Röhrenkompressor-Plugin um dsp::dynamics::TubeCompressor: träge Regelung nach Lautheit,
/// programmabhängiges Release, Röhrenstufe mit Drive und Charakter, Mix, Sidechain.
/// Feste Latenz (Oversampling der Röhrenstufe), dem Host gemeldet.
class TubeCompressorProcessor final : public InternalPlugin
{
public:
    TubeCompressorProcessor();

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
    std::atomic<float>& attackMs;
    std::atomic<float>& releaseMs;
    std::atomic<float>& driveDb;
    std::atomic<float>& character;
    std::atomic<float>& outputDb;
    std::atomic<float>& mix;
    std::atomic<float>& externalSidechain;
    std::atomic<float>& detectorHighPassHz;

    dsp::dynamics::TubeCompressor compressor;
    bool prepared = false;
    std::atomic<float> gainReductionDb = 0.0f;
    std::atomic<float> inputLevelDb = -100.0f;
};

} // namespace fk::plugins
