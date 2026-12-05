#pragma once

#include "fk/dsp/reverb/FdnReverb.h"
#include "fk/dsp/reverb/RoomReverb.h"
#include "fk/plugins/InternalPlugin.h"

#include <vector>

namespace fk::plugins
{

/// Hall-Plugin. Als Insert mit Mix-Regler, auf einer FX-Spur mit Mix 100 %.
///
/// Raumprofile Room, Chamber, Hall, Cathedral, Plate und Ambience rechnet dsp::reverb::RoomReverb
/// (frühe Reflexionen, Nachhall mit getrennter Bass- und Höhendämpfung, Freeze, Ducking).
/// Das Profil Classic ist der frühere Hall (dsp::reverb::FdnReverb); Projekte von vor den Profilen
/// laden damit und klingen unverändert.
///
/// Werks-Programme: fertige Räume als Programme des Plugins (getNumPrograms).
class ReverbProcessor final : public InternalPlugin
{
public:
    ReverbProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// So lange klingt der Hall nach dem letzten Ton (für Export und Bake).
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void stateRestored (const juce::StringArray& savedParameterIds) override;

    std::atomic<float>& preDelayMs;
    std::atomic<float>& decaySeconds;
    std::atomic<float>& sizePercent;
    std::atomic<float>& dampingHz;
    std::atomic<float>& lowCutHz;
    std::atomic<float>& diffusionPercent;
    std::atomic<float>& modulationPercent;
    std::atomic<float>& widthPercent;
    std::atomic<float>& mixPercent;
    std::atomic<float>& profileChoice;
    std::atomic<float>& earlyPercent;
    std::atomic<float>& bassDecayPercent;
    std::atomic<float>& highCutHz;
    std::atomic<float>& duckingPercent;
    std::atomic<float>& freeze;

    dsp::reverb::FdnReverb classicReverb;
    dsp::reverb::RoomReverb roomReverb;
    bool lastWasClassic = false;
    int currentProgram = 0;
    std::vector<float> wetLeft;
    std::vector<float> wetRight;
};

} // namespace fk::plugins
