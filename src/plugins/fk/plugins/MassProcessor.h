#pragma once

#include "fk/dsp/dynamics/MassStage.h"
#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/ui/Scenes.h"

namespace fk::plugins
{

/// FK Mass: ein Regler, der eine Spur dichter und größer macht (dsp::dynamics::MassStage):
/// hebt in drei Bändern Leises gegen die eigene Spitze an, gleicht die Bänder an, zieht den Bass
/// zur Mitte und rundet Spitzen. Bei 0 % bleibt das Signal bitgleich. Keine Latenz.
class MassProcessor final : public InternalPlugin
{
public:
    MassProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// Größte Anhebung eines Bandes im letzten Block in dB (≥ 0).
    [[nodiscard]] float getBoostDb() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>& amount;
    std::atomic<float>& outputDb;

    dsp::dynamics::MassStage mass;
    ui::LevelProbe inputProbe; ///< Eingangspegel für die Grafik
};

} // namespace fk::plugins
