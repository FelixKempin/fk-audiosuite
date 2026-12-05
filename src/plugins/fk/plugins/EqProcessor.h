#pragma once

#include "fk/dsp/filters/ParametricEq.h"
#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/analysis/SpectrumAnalyser.h"

#include <array>
#include <vector>

namespace fk::plugins
{

/// Parametrischer EQ: acht Bänder (Glocke, Kuhschwanz, Kerbe; Stereo, Mitte oder Seite), Hochpass
/// und Tiefpass mit 12, 24 oder 48 dB je Oktave, Ausgangspegel. Der Klang kommt aus
/// dsp::filters::ParametricEq.
///
/// Die Bänder 2, 4, 6 und 8 und der Hochpass tragen die Parameter-IDs des früheren 4-Band-EQ
/// (low, lowMid, highMid, high; hpOn, hpFreq); ihre Werkstypen sind die früheren festen Typen.
/// Alte Projekte laden unverändert.
class EqProcessor final : public InternalPlugin
{
public:
    static constexpr std::size_t numBands = dsp::filters::ParametricEq::numBands;

    EqProcessor();

    [[nodiscard]] static Info info();
    [[nodiscard]] ui::PanelDescription describePanel() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using InternalPlugin::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    /// Ein Band für die Oberfläche: Parameter-IDs (gainId/qId leer bei Hoch- und Tiefpass) und Kurzname.
    struct BandDescription
    {
        juce::String frequencyId;
        juce::String gainId;
        juce::String qId;
        juce::String shortLabel;
        juce::String typeId;      ///< leer bei Hoch- und Tiefpass
        juce::String placementId; ///< Stereo, Mitte, Seite
        juce::String enabledId;
    };

    /// Hochpass zuerst, dann die acht Bänder, dann der Tiefpass.
    [[nodiscard]] static std::vector<BandDescription> describeBands();

    /// Frequenzgang aller aktiven Filter in dB aus den aktuellen Parametern (Message-Thread,
    /// rechnet die Koeffizienten je Aufruf neu; für die Kurve, nicht für den Audio-Pfad).
    [[nodiscard]] float getMagnitudeDb (float frequencyHz) const;

    [[nodiscard]] analysis::SpectrumAnalyser& getSpectrumAnalyser() noexcept;

    /// Das in der Oberfläche gewählte Band (0 bis 7). Nur Message-Thread: Die Griffe über dem
    /// Spektrum setzen es, die Reglerleiste darunter folgt.
    [[nodiscard]] juce::Value& getSelectedBand() noexcept;

private:
    struct BandParameters
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* placement = nullptr;
        std::atomic<float>* frequencyHz = nullptr;
        std::atomic<float>* gainDb = nullptr;
        std::atomic<float>* q = nullptr;
    };

    struct CutParameters
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* frequencyHz = nullptr;
        std::atomic<float>* slope = nullptr;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    [[nodiscard]] dsp::filters::ParametricEq::Settings readSettings() const noexcept;

    std::atomic<double> currentSampleRate { 44100.0 };
    analysis::SpectrumAnalyser spectrumAnalyser;
    CutParameters highPassParameters;
    CutParameters lowPassParameters;
    std::array<BandParameters, numBands> bandParameters;
    std::atomic<float>& outputDb;
    dsp::filters::ParametricEq equaliser;
    juce::Value selectedBand { juce::var (0) };
};

} // namespace fk::plugins
