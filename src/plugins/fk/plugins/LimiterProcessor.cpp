#include "fk/plugins/LimiterProcessor.h"
#include "fk/plugins/ui/Scenes.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto ceilingId = "ceiling";
constexpr auto releaseId = "release";
constexpr auto inputId = "input";
constexpr auto autoReleaseId = "autorelease";
constexpr auto truePeakId = "truepeak";
} // namespace

LimiterProcessor::LimiterProcessor()
    : InternalPlugin (info(), createLayout())
    , inputDb (parameter (inputId))
    , ceilingDb (parameter (ceilingId))
    , releaseMs (parameter (releaseId))
    , autoRelease (parameter (autoReleaseId))
    , truePeak (parameter (truePeakId))
{
}

InternalPlugin::Info LimiterProcessor::info()
{
    return { "FK Limiter", "Dynamik", 0x464b0004 };
}

juce::AudioProcessorValueTreeState::ParameterLayout LimiterProcessor::createLayout()
{
    using Attributes = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ceilingId, 1 },
                                                             TRANS ("Ceiling"),
                                                             juce::NormalisableRange<float> (-12.0f, 0.0f, 0.1f),
                                                             -0.3f,
                                                             Attributes().withLabel ("dB")));
    layout.add (
        std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { releaseId, 1 },
                                                     TRANS ("Release"),
                                                     juce::NormalisableRange<float> (10.0f, 1000.0f, 1.0f, 0.4f),
                                                     100.0f,
                                                     Attributes().withLabel ("ms")));
    // Später hinzugekommen (hinten angefügt): Eingangspegel, Auto-Release, True Peak.
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { inputId, 1 },
                                                             TRANS ("Input"),
                                                             juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f),
                                                             0.0f,
                                                             Attributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { autoReleaseId, 1 }, TRANS ("Auto Release"), false));
    layout.add (
        std::make_unique<juce::AudioParameterBool> (juce::ParameterID { truePeakId, 1 }, TRANS ("True Peak"), true));
    return layout;
}

void LimiterProcessor::prepareToPlay (double sampleRate, int)
{
    limiter.prepare (sampleRate, lookaheadMs);
    setLatencySamples (static_cast<int> (limiter.getLatencySamples()));
}

void LimiterProcessor::releaseResources()
{
    limiter.reset();
}

void LimiterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    inputProbe.push (buffer); // Eingangspegel für die Anzeige

    if (buffer.getNumChannels() < 2)
        return;

    limiter.setCeilingDb (ceilingDb.load());
    limiter.setReleaseMs (releaseMs.load());
    limiter.setAutoRelease (autoRelease.load() > 0.5f);
    limiter.setTruePeak (truePeak.load() > 0.5f);
    buffer.applyGain (juce::Decibels::decibelsToGain (inputDb.load()));

    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    limiter.process (std::span<float> (buffer.getWritePointer (0), numSamples),
                     std::span<float> (buffer.getWritePointer (1), numSamples));

    gainReductionDb.store (limiter.getCurrentGainReductionDb());
}

void LimiterProcessor::stateRestored (const juce::StringArray& savedParameterIds)
{
    if (! savedParameterIds.contains (truePeakId))
        if (auto* parameter = parameters.getParameter (truePeakId))
            parameter->setValueNotifyingHost (0.0f);
}

float LimiterProcessor::getGainReductionDb() const noexcept
{
    return gainReductionDb.load();
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription LimiterProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeLevelHistoryScene (getParameterState(), { .readLevelDb = [this] { return inputProbe.readDb(); }, .readChangeDb = [this] { return getGainReductionDb(); }, .lineId = "ceiling", .lineLabel = TRANS ("Ceiling"), .amountId = {}, .minDb = -36.0f }); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Limiter"),
                   .controls = { ui::knob (inputId, TRANS ("Raises the level into the limiter: more input, louder and denser")),
                                 ui::knob (ceilingId, TRANS ("Maximum output level; nothing gets past it")),
                                 ui::gainReduction ([this] { return getGainReductionDb(); }) } },
                 { .title = TRANS ("Release"),
                   .controls = { ui::knob (releaseId, TRANS ("How fast the level comes back after a peak. Short: loud but can distort bass. Long: clean but can pump")),
                                 ui::knob (autoReleaseId, TRANS ("Adapts the release to the material: single hits recover quickly, dense passages are held longer")),
                                 ui::knob (truePeakId, TRANS ("Also catches peaks between the samples, so the converter and MP3 encoders do not clip. Recommended on the master")) } } } };
}
// clang-format on

} // namespace fk::plugins
