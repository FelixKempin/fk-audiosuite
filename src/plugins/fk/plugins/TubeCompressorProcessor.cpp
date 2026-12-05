#include "fk/plugins/TubeCompressorProcessor.h"

#include "fk/plugins/ui/TransferView.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto thresholdId = "threshold";
constexpr auto ratioId = "ratio";
constexpr auto attackId = "attack";
constexpr auto releaseId = "release";
constexpr auto driveId = "drive";
constexpr auto characterId = "character";
constexpr auto outputId = "output";
constexpr auto mixId = "mix";
constexpr auto sidechainId = "sidechain";
constexpr auto detectorHighPassId = "schighpass";

std::unique_ptr<juce::AudioParameterFloat> floatParameter (
    const char* id, const juce::String& name, juce::NormalisableRange<float> range, float value, const char* unit)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, range, value, juce::AudioParameterFloatAttributes().withLabel (unit));
}
} // namespace

TubeCompressorProcessor::TubeCompressorProcessor()
    : InternalPlugin (info(), createLayout())
    , thresholdDb (parameter (thresholdId))
    , ratio (parameter (ratioId))
    , attackMs (parameter (attackId))
    , releaseMs (parameter (releaseId))
    , driveDb (parameter (driveId))
    , character (parameter (characterId))
    , outputDb (parameter (outputId))
    , mix (parameter (mixId))
    , externalSidechain (parameter (sidechainId))
    , detectorHighPassHz (parameter (detectorHighPassId))
{
}

InternalPlugin::Info TubeCompressorProcessor::info()
{
    return { .name = "FK Tube Compressor", .category = "Dynamik", .uniqueId = 0x464b000a, .hasSidechain = true };
}

juce::AudioProcessorValueTreeState::ParameterLayout TubeCompressorProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (thresholdId, TRANS ("Threshold"), { -40.0f, 0.0f, 0.1f }, -18.0f, "dB"));
    layout.add (floatParameter (ratioId, TRANS ("Ratio"), { 1.5f, 10.0f, 0.1f, 0.5f }, 3.0f, ":1"));
    layout.add (floatParameter (attackId, TRANS ("Attack"), { 1.0f, 100.0f, 0.1f, 0.4f }, 15.0f, "ms"));
    layout.add (floatParameter (releaseId, TRANS ("Release"), { 50.0f, 2000.0f, 1.0f, 0.4f }, 250.0f, "ms"));
    layout.add (floatParameter (driveId, TRANS ("Drive"), { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    layout.add (floatParameter (characterId, TRANS ("Character"), { -100.0f, 100.0f, 1.0f }, 0.0f, "%"));
    layout.add (floatParameter (outputId, TRANS ("Output"), { -12.0f, 24.0f, 0.1f }, 0.0f, "dB"));
    layout.add (floatParameter (mixId, TRANS ("Mix"), { 0.0f, 100.0f, 1.0f }, 100.0f, "%"));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { sidechainId, 1 }, TRANS ("Ext. Sidechain"), false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { detectorHighPassId, 1 },
        TRANS ("SC High Pass"),
        juce::NormalisableRange<float> (10.0f, 500.0f, 1.0f, 0.4f),
        10.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float value, int)
            { return value < 20.0f ? TRANS ("Off") : juce::String (juce::roundToInt (value)) + " Hz"; })));
    return layout;
}

void TubeCompressorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    compressor.prepare (sampleRate, static_cast<std::size_t> (std::max (1, samplesPerBlock)));
    prepared = true;
    setLatencySamples (static_cast<int> (compressor.getLatencySamples()));
}

void TubeCompressorProcessor::releaseResources()
{
    compressor.reset();
}

void TubeCompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || ! prepared)
        return;

    compressor.setThresholdDb (thresholdDb.load());
    compressor.setRatio (ratio.load());
    compressor.setAttackMs (attackMs.load());
    compressor.setReleaseMs (releaseMs.load());
    compressor.setDriveDb (driveDb.load());
    compressor.setCharacter (character.load() * 0.01f);
    compressor.setOutputDb (outputDb.load());
    compressor.setMix (mix.load() * 0.01f);
    compressor.setDetectorHighPassHz (detectorHighPassHz.load());

    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    const std::span<float> left (buffer.getWritePointer (0), numSamples);
    const std::span<float> right (buffer.getWritePointer (1), numSamples);

    auto sidechain = externalSidechain.load() > 0.5f ? sidechainOf (buffer) : std::nullopt;
    auto& detector = sidechain ? *sidechain : buffer;
    inputLevelDb.store (
        juce::Decibels::gainToDecibels (juce::jmax (detector.getMagnitude (0, 0, buffer.getNumSamples()),
                                                    detector.getMagnitude (1, 0, buffer.getNumSamples())),
                                        -100.0f));

    if (sidechain)
        compressor.process (left,
                            right,
                            std::span<const float> (sidechain->getReadPointer (0), numSamples),
                            std::span<const float> (sidechain->getReadPointer (1), numSamples));
    else
        compressor.process (left, right);

    gainReductionDb.store (compressor.getCurrentGainReductionDb());
}

float TubeCompressorProcessor::getGainReductionDb() const noexcept
{
    return gainReductionDb.load();
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription TubeCompressorProcessor::describePanel()
{
    const auto transfer = [this] (float inputDb)
    {
        dsp::dynamics::GainComputer computer;
        computer.setThresholdDb (thresholdDb.load());
        computer.setRatio (ratio.load());
        computer.setKneeDb (12.0f);
        return inputDb + computer.computeGainReductionDb (inputDb) + outputDb.load();
    };

    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Curve"),
                   .scene =
                       [this, transfer]
                   {
                       return std::make_unique<ui::TransferView> (
                           transfer,
                           ui::TransferView::Axis { -60.0f, 0.0f, TRANS ("Input dB"), { -48.0f, -36.0f, -24.0f, -12.0f } },
                           ui::TransferView::Axis { -60.0f, 12.0f, TRANS ("Output dB"), { -48.0f, -36.0f, -24.0f, -12.0f, 0.0f } },
                           [this, transfer]() -> std::optional<juce::Point<float>>
                           {
                               const auto level = inputLevelDb.load();

                               if (level < -59.0f)
                                   return std::nullopt;

                               return juce::Point<float> (level, transfer (level));
                           });
                   },
                   .sceneHeight = 200 },
                 { .title = TRANS ("Dynamics"),
                   .controls = { ui::knob (thresholdId),
                                 ui::knob (ratioId),
                                 ui::knob (attackId),
                                 ui::knob (releaseId, TRANS ("Release after short peaks. After long loud passages the compressor lets go up to five times slower by itself")),
                                 ui::gainReduction ([this] { return getGainReductionDb(); }) } },
                 { .title = TRANS ("Tube"),
                   .controls = { ui::knob (driveId, TRANS ("How hard the tube stage is driven: more overtones and density, the level of quiet passages stays the same")),
                                 ui::knob (characterId, TRANS ("Operating point of the tube. Left: softer and warmer (more second harmonic). Right: harder, more bite")) } },
                 { .title = TRANS ("Sidechain"),
                   .controls = { ui::knob (sidechainId, TRANS ("Measure the level of another track (e.g. the kick ducks the bass). Source: right-click the insert slot, then Sidechain source")),
                                 ui::knob (detectorHighPassId, TRANS ("The compressor ignores everything below this frequency when measuring. Keeps kick and bass from pulling the whole mix down")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (outputId),
                                 ui::knob (mixId, TRANS ("Blends the uncompressed signal back in (parallel compression): dense but still lively")) } } } };
}
// clang-format on

} // namespace fk::plugins
