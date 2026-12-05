#pragma once

#include "fk/dsp/spatial/StereoEnhancer.h"
#include "fk/plugins/InternalPlugin.h"

namespace fk::plugins
{

/// Stereo-Werkzeug um dsp::spatial::StereoEnhancer: Breite, Bass zur Mitte, künstliche Breite für
/// schmale Quellen (monokompatibel), Ausgangspegel und Anzeige der Korrelation. Keine Latenz.
class StereoEnhancerProcessor final : public InternalPlugin
{
public:
    StereoEnhancerProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// Korrelation am Ausgang, −1 bis +1.
    [[nodiscard]] float getCorrelation() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>& widthPercent;
    std::atomic<float>& bassMonoHz;
    std::atomic<float>& enhancePercent;
    std::atomic<float>& outputDb;

    dsp::spatial::StereoEnhancer enhancer;
    std::atomic<float> correlation = 0.0f;
};

} // namespace fk::plugins
