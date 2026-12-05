#pragma once

#include "fk/dsp/dynamics/MultibandCompressor.h"
#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/analysis/SpectrumAnalyser.h"

#include <array>

namespace fk::plugins
{

/// Multiband-Kompressor-Plugin um dsp::dynamics::MultibandCompressor: vier Bänder mit je
/// Threshold, Ratio, Attack, Release, Gain, Solo und Bypass, drei Trennfrequenzen, Sidechain.
class MultibandCompressorProcessor final : public InternalPlugin
{
public:
    MultibandCompressorProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// Für die Szene (MultibandView): Spektrum des Ausgangs und die Kennungen der Parameter.
    [[nodiscard]] analysis::SpectrumAnalyser& getSpectrumAnalyser() noexcept { return spectrumAnalyser; }
    [[nodiscard]] static juce::String crossoverParameterId (std::size_t index);
    [[nodiscard]] static juce::String bandParameterId (std::size_t band, const char* suffix);
    [[nodiscard]] static const char* bandName (std::size_t band);

    /// Absenkung eines Bandes in dB (≤ 0); Band 0 ist das tiefste.
    [[nodiscard]] float getBandReductionDb (std::size_t band) const noexcept;

private:
    static constexpr std::size_t numBands = dsp::dynamics::MultibandCompressor::numBands;

    /// Die Parameter eines Bandes als Atomics.
    struct BandParameters
    {
        std::atomic<float>* thresholdDb = nullptr;
        std::atomic<float>* ratio = nullptr;
        std::atomic<float>* attackMs = nullptr;
        std::atomic<float>* releaseMs = nullptr;
        std::atomic<float>* gainDb = nullptr;
        std::atomic<float>* solo = nullptr;
        std::atomic<float>* bypass = nullptr;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::array<std::atomic<float>*, numBands - 1> crossoverHz {};
    std::array<BandParameters, numBands> bandParameters;
    std::atomic<float>& externalSidechain;
    std::atomic<float>& outputDb;

    dsp::dynamics::MultibandCompressor compressor;
    std::array<float, numBands - 1> lastCrossovers {};
    std::array<std::atomic<float>, numBands> bandReductionDb {};
    analysis::SpectrumAnalyser spectrumAnalyser;
};

} // namespace fk::plugins
