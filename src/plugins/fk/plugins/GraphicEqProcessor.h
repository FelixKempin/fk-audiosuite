#pragma once

#include "fk/dsp/filters/GraphicEq.h"
#include "fk/plugins/InternalPlugin.h"

#include <vector>

namespace fk::plugins
{

/// Grafischer EQ um dsp::filters::GraphicEq, als zwei Plugins aus einer Klasse:
/// FK Graphic EQ 10 (Oktavbänder) und FK Graphic EQ 30 (Terzbänder). Je Band ein Fader
/// (±12 dB), dazu der Ausgangspegel. Keine Latenz.
class GraphicEqProcessor final : public InternalPlugin
{
public:
    /// bandCount: 10 oder 30.
    explicit GraphicEqProcessor (std::size_t bandCount);

    [[nodiscard]] static Info info (std::size_t bandCount);
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    [[nodiscard]] std::size_t getBandCount() const noexcept { return bandCount; }
    [[nodiscard]] static juce::String bandParameterId (std::size_t band);

    /// Beschriftung eines Bandes: "31", "1k", "12k5".
    [[nodiscard]] static juce::String bandLabel (std::size_t bandCount, std::size_t band);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (std::size_t bandCount);

    std::size_t bandCount;
    std::vector<std::atomic<float>*> gains;
    std::atomic<float>& outputDb;
    dsp::filters::GraphicEq equaliser;
};

} // namespace fk::plugins
