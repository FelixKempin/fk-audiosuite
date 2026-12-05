#include "fk/plugins/MassProcessor.h"

#include "fk/plugins/ui/Scenes.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto amountId = "amount";
constexpr auto outputId = "output";
} // namespace

MassProcessor::MassProcessor()
    : InternalPlugin (info(), createLayout())
    , amount (parameter (amountId))
    , outputDb (parameter (outputId))
{
}

InternalPlugin::Info MassProcessor::info()
{
    return { .name = "FK Mass", .category = "Dynamik", .uniqueId = 0x464b000c };
}

juce::AudioProcessorValueTreeState::ParameterLayout MassProcessor::createLayout()
{
    using Attributes = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { amountId, 1 },
                                                             TRANS ("Mass"),
                                                             juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),
                                                             30.0f,
                                                             Attributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { outputId, 1 },
                                                             TRANS ("Output"),
                                                             juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f),
                                                             0.0f,
                                                             Attributes().withLabel ("dB")));
    return layout;
}

void MassProcessor::prepareToPlay (double sampleRate, int)
{
    mass.prepare (sampleRate);
}

void MassProcessor::releaseResources()
{
    mass.reset();
}

void MassProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    inputProbe.push (buffer); // Eingangspegel für die Anzeige

    if (buffer.getNumChannels() < 2)
        return;

    mass.setAmount (amount.load() * 0.01f);
    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    mass.process (std::span<float> (buffer.getWritePointer (0), numSamples),
                  std::span<float> (buffer.getWritePointer (1), numSamples));

    const float output = outputDb.load();

    if (output != 0.0f)
        buffer.applyGain (juce::Decibels::decibelsToGain (output));
}

float MassProcessor::getBoostDb() const noexcept
{
    return mass.getBoostDb();
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription MassProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeLevelHistoryScene (getParameterState(), { .readLevelDb = [this] { return inputProbe.readDb(); }, .readChangeDb = [this] { return getBoostDb(); }, .lineId = {}, .lineLabel = {}, .amountId = "amount", .minDb = -60.0f }); },
                   .sceneHeight = 150 }, { .title = TRANS ("Mass"),
                             .controls = { ui::knob (amountId, TRANS ("Makes the sound denser and bigger: quiet details and tails come forward, lows and highs move closer to the mids, the bass narrows to the centre. Peaks stay where they are")),
                                           ui::knob (outputId),
                                           ui::status ([this] { return "+" + juce::String (getBoostDb(), 1) + " dB"; }) } } } };
}
// clang-format on

} // namespace fk::plugins
