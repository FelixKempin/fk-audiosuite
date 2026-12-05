#pragma once

#include "fk/dsp/delay/DelayLine.h"
#include "fk/dsp/nonlinear/Clipper.h"
#include "fk/dsp/nonlinear/HalfbandOversampler.h"
#include "fk/plugins/InternalPlugin.h"

#include <array>

namespace fk::plugins
{

/// Clipper: Eingangspegel → Kennlinie (hart bis weich, wahlweise 2-, 4- oder 8-fach überabgetastet)
/// → Ausgang. Zeigt, um wie viel die lauteste Spitze des Blocks gekappt wurde.
///
/// Die Laufzeit ist bei jeder Oversampling-Stufe gleich (die der 8-fachen); kleinere Stufen werden
/// aufgefüllt. So ändert sich die gemeldete Latenz nicht, wenn man die Stufe umschaltet.
class ClipperProcessor final : public InternalPlugin
{
public:
    ClipperProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// Kappung der lautesten Spitze im letzten Block in dB (≤ 0).
    [[nodiscard]] float getGainReductionDb() const noexcept;

private:
    static constexpr std::size_t numChannels = 2;
    static constexpr std::size_t numFactors = 4; ///< aus, 2-, 4-, 8-fach

    struct Channel
    {
        std::array<dsp::nonlinear::HalfbandOversampler, numFactors> oversamplers;
        dsp::delay::DelayLine padding;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>& inputDb;
    std::atomic<float>& ceilingDb;
    std::atomic<float>& softness;
    std::atomic<float>& oversamplingChoice;
    std::atomic<float>& outputDb;

    dsp::nonlinear::Clipper clipper;
    std::array<Channel, numChannels> channels;
    std::size_t maxBlockSize = 0;
    std::size_t latencySamples = 0;
    std::size_t lastFactorIndex = 0;
    std::atomic<float> gainReductionDb = 0.0f;
};

} // namespace fk::plugins
