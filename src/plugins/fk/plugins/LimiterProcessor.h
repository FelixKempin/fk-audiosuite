#pragma once

#include "fk/dsp/dynamics/Limiter.h"
#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/ui/Scenes.h"

namespace fk::plugins
{

/// Limiter-Plugin um dsp::dynamics::Limiter: Eingangspegel, Ceiling, Release (fest oder automatisch),
/// True Peak. Meldet die Lookahead-Latenz an den Host (PDC).
class LimiterProcessor final : public InternalPlugin
{
public:
    LimiterProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    [[nodiscard]] float getGainReductionDb() const noexcept;

private:
    static constexpr double lookaheadMs = 5.0;

    /// Projekte von vor True Peak: dort bleibt es aus, wie sie gespeichert wurden.
    void stateRestored (const juce::StringArray& savedParameterIds) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>& inputDb;
    std::atomic<float>& ceilingDb;
    std::atomic<float>& releaseMs;
    std::atomic<float>& autoRelease;
    std::atomic<float>& truePeak;

    dsp::dynamics::Limiter limiter;
    std::atomic<float> gainReductionDb = 0.0f;
    ui::LevelProbe inputProbe; ///< Eingangspegel für die Grafik
};

} // namespace fk::plugins
