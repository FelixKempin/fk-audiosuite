#pragma once

#include "fk/dsp/delay/TubeDelay.h"
#include "fk/plugins/InternalPlugin.h"

#include <vector>

namespace fk::plugins
{

/// Röhren-Bandecho um dsp::delay::TubeDelay: Röhrensättigung in der Rückkopplung (bis über 100 %,
/// Selbstoszillation), Tone, Wow & Flutter, Tempo-Sync wie FK Delay.
class TubeDelayProcessor final : public InternalPlugin
{
public:
    TubeDelayProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    double getTailLengthSeconds() const override;

    /// Aktuelle Verzögerung in Sekunden (für die Anzeige und Tests), nach Sync und Tempo.
    [[nodiscard]] float getDelaySeconds() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    [[nodiscard]] float computeDelaySeconds (double bpm) const noexcept;

    std::atomic<float>& sync;
    std::atomic<float>& timeMs;
    std::atomic<float>& note;
    std::atomic<float>& feedbackPercent;
    std::atomic<float>& driveDb;
    std::atomic<float>& toneHz;
    std::atomic<float>& wowFlutterPercent;
    std::atomic<float>& mixPercent;

    dsp::delay::TubeDelay delay;
    std::vector<float> wetLeft;
    std::vector<float> wetRight;
    std::atomic<float> currentDelaySeconds = 0.0f;
};

} // namespace fk::plugins
