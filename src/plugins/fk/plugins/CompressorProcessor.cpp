#include "fk/plugins/CompressorProcessor.h"

#include "fk/dsp/dynamics/GainComputer.h"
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
constexpr auto kneeId = "knee";
constexpr auto makeupId = "makeup";
constexpr auto sidechainId = "sidechain";
constexpr auto autoMakeupId = "automakeup";
constexpr auto mixId = "mix";
constexpr auto detectorHighPassId = "schighpass";
constexpr auto lookaheadId = "lookahead";

constexpr float maxLookaheadMs = 10.0f;
} // namespace

CompressorProcessor::CompressorProcessor()
    : InternalPlugin (info(), createLayout())
    , thresholdDb (parameter (thresholdId))
    , ratio (parameter (ratioId))
    , attackMs (parameter (attackId))
    , releaseMs (parameter (releaseId))
    , kneeDb (parameter (kneeId))
    , makeupDb (parameter (makeupId))
    , externalSidechain (parameter (sidechainId))
    , autoMakeup (parameter (autoMakeupId))
    , mix (parameter (mixId))
    , detectorHighPassHz (parameter (detectorHighPassId))
    , lookaheadMs (parameter (lookaheadId))
{
    parameters.addParameterListener (lookaheadId, this);
}

CompressorProcessor::~CompressorProcessor()
{
    parameters.removeParameterListener (lookaheadId, this);
    cancelPendingUpdate();
}

InternalPlugin::Info CompressorProcessor::info()
{
    return { .name = "FK Compressor", .category = "Dynamik", .uniqueId = 0x464b0003, .hasSidechain = true };
}

juce::AudioProcessorValueTreeState::ParameterLayout CompressorProcessor::createLayout()
{
    using Attributes = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { thresholdId, 1 },
                                                             TRANS ("Threshold"),
                                                             juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f),
                                                             -18.0f,
                                                             Attributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ratioId, 1 },
                                                             TRANS ("Ratio"),
                                                             juce::NormalisableRange<float> (1.0f, 20.0f, 0.1f, 0.4f),
                                                             4.0f,
                                                             Attributes().withLabel (":1")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { attackId, 1 },
                                                             TRANS ("Attack"),
                                                             juce::NormalisableRange<float> (0.1f, 200.0f, 0.1f, 0.3f),
                                                             10.0f,
                                                             Attributes().withLabel ("ms")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { releaseId, 1 },
                                                             TRANS ("Release"),
                                                             juce::NormalisableRange<float> (5.0f, 2000.0f, 1.0f, 0.3f),
                                                             100.0f,
                                                             Attributes().withLabel ("ms")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kneeId, 1 },
                                                             TRANS ("Knee"),
                                                             juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f),
                                                             6.0f,
                                                             Attributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { makeupId, 1 },
                                                             TRANS ("Makeup"),
                                                             juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f),
                                                             0.0f,
                                                             Attributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { sidechainId, 1 }, TRANS ("Ext. Sidechain"), false));

    // Später hinzugekommen (hinten angefügt): Auto-Makeup, Mix, Hochpass im Messweg, Vorausschau.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { autoMakeupId, 1 }, TRANS ("Auto Makeup"), false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { mixId, 1 },
                                                             TRANS ("Mix"),
                                                             juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),
                                                             100.0f,
                                                             Attributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { detectorHighPassId, 1 },
        TRANS ("SC High Pass"),
        juce::NormalisableRange<float> (10.0f, 500.0f, 1.0f, 0.4f),
        10.0f,
        Attributes().withStringFromValueFunction (
            [] (float value, int)
            { return value < 20.0f ? TRANS ("Off") : juce::String (juce::roundToInt (value)) + " Hz"; })));
    layout.add (
        std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { lookaheadId, 1 },
                                                     TRANS ("Lookahead"),
                                                     juce::NormalisableRange<float> (0.0f, maxLookaheadMs, 0.1f),
                                                     0.0f,
                                                     Attributes().withLabel ("ms")));
    return layout;
}

void CompressorProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    compressor.prepare (sampleRate, maxLookaheadMs);
    applyLookahead();
}

void CompressorProcessor::parameterChanged (const juce::String&, float)
{
    triggerAsyncUpdate();
}

void CompressorProcessor::handleAsyncUpdate()
{
    applyLookahead();
}

void CompressorProcessor::applyLookahead()
{
    if (currentSampleRate <= 0.0)
        return;

    const int samples = juce::roundToInt (static_cast<double> (lookaheadMs.load()) * 0.001 * currentSampleRate);
    lookaheadSamples.store (samples);
    setLatencySamples (samples);
}

void CompressorProcessor::releaseResources()
{
    compressor.reset();
}

void CompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    compressor.setThresholdDb (thresholdDb.load());
    compressor.setRatio (ratio.load());
    compressor.setKneeDb (kneeDb.load());
    compressor.setAttackMs (attackMs.load());
    compressor.setReleaseMs (releaseMs.load());
    compressor.setMakeupGainDb (makeupDb.load());
    compressor.setAutoMakeup (autoMakeup.load() > 0.5f);
    compressor.setMix (mix.load() * 0.01f);
    compressor.setDetectorHighPassHz (detectorHighPassHz.load());
    compressor.setLookaheadSamples (static_cast<std::size_t> (lookaheadSamples.load()));

    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    const std::span<float> left (buffer.getWritePointer (0), numSamples);
    const std::span<float> right (buffer.getWritePointer (1), numSamples);

    // Externe Sidechain: messen an der anderen Spur, absenken das eigene Signal.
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

float CompressorProcessor::getGainReductionDb() const noexcept
{
    return gainReductionDb.load();
}

float CompressorProcessor::getInputLevelDb() const noexcept
{
    return inputLevelDb.load();
}

float CompressorProcessor::transferDb (float inputDb) const noexcept
{
    dsp::dynamics::GainComputer computer;
    computer.setThresholdDb (thresholdDb.load());
    computer.setRatio (ratio.load());
    computer.setKneeDb (kneeDb.load());
    const float autoDb = autoMakeup.load() > 0.5f ? -0.5f * computer.computeGainReductionDb (0.0f) : 0.0f;
    return inputDb + computer.computeGainReductionDb (inputDb) + makeupDb.load() + autoDb;
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription CompressorProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Curve"),
                   .scene =
                       [this]
                   {
                       return std::make_unique<ui::TransferView> (
                           [this] (float inputDb) { return transferDb (inputDb); },
                           ui::TransferView::Axis { -60.0f, 0.0f, TRANS ("Input dB"), { -48.0f, -36.0f, -24.0f, -12.0f } },
                           ui::TransferView::Axis {
                               -60.0f, 12.0f, TRANS ("Output dB"), { -48.0f, -36.0f, -24.0f, -12.0f, 0.0f } },
                           [this]() -> std::optional<juce::Point<float>>
                           {
                               const auto level = getInputLevelDb();

                               if (level < -59.0f)
                                   return std::nullopt;

                               return juce::Point<float> (level, transferDb (level));
                           });
                   },
                   .sceneHeight = 200 },
                 { .title = TRANS ("Dynamics"),
                   .controls = { ui::knob (thresholdId),
                                 ui::knob (ratioId),
                                 ui::knob (kneeId),
                                 ui::gainReduction ([this] { return getGainReductionDb(); }) } },
                 { .title = TRANS ("Time"),
                   .controls = { ui::knob (attackId),
                                 ui::knob (releaseId),
                                 ui::knob (lookaheadId, TRANS ("Delays the signal so the compressor reacts before a peak arrives. Catches fast transients; adds latency, so leave at 0 while recording")) } },
                 { .title = TRANS ("Sidechain"),
                   .controls = { ui::knob (sidechainId, TRANS ("Measure the level of another track (e.g. the kick ducks the bass). Source: right-click the insert slot, then Sidechain source")),
                                 ui::knob (detectorHighPassId, TRANS ("The compressor ignores everything below this frequency when measuring. Keeps kick and bass from pulling the whole mix down")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (makeupId),
                                 ui::knob (autoMakeupId, TRANS ("Makes up for the level the compression takes away, depending on threshold and ratio")),
                                 ui::knob (mixId, TRANS ("Blends the uncompressed signal back in (parallel compression): dense but still lively")) } } } };
}
// clang-format on

} // namespace fk::plugins
