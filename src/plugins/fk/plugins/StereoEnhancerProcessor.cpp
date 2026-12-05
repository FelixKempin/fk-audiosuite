#include "fk/plugins/StereoEnhancerProcessor.h"

#include "fk/plugins/ui/Scenes.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto widthId = "width";
constexpr auto bassMonoId = "bassmono";
constexpr auto enhanceId = "enhance";
constexpr auto outputId = "output";
} // namespace

StereoEnhancerProcessor::StereoEnhancerProcessor()
    : InternalPlugin (info(), createLayout())
    , widthPercent (parameter (widthId))
    , bassMonoHz (parameter (bassMonoId))
    , enhancePercent (parameter (enhanceId))
    , outputDb (parameter (outputId))
{
}

InternalPlugin::Info StereoEnhancerProcessor::info()
{
    return { .name = "FK Stereo Enhancer", .category = "Utility", .uniqueId = 0x464b0010 };
}

juce::AudioProcessorValueTreeState::ParameterLayout StereoEnhancerProcessor::createLayout()
{
    using Attributes = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { widthId, 1 },
                                                             TRANS ("Width"),
                                                             juce::NormalisableRange<float> (0.0f, 200.0f, 1.0f),
                                                             100.0f,
                                                             Attributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { bassMonoId, 1 },
        TRANS ("Bass Mono"),
        juce::NormalisableRange<float> (10.0f, 500.0f, 1.0f, 0.5f),
        10.0f,
        Attributes().withStringFromValueFunction (
            [] (float value, int)
            { return value < 20.0f ? TRANS ("Off") : juce::String (juce::roundToInt (value)) + " Hz"; })));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { enhanceId, 1 },
                                                             TRANS ("Enhance"),
                                                             juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),
                                                             0.0f,
                                                             Attributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { outputId, 1 },
                                                             TRANS ("Output"),
                                                             juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f),
                                                             0.0f,
                                                             Attributes().withLabel ("dB")));
    return layout;
}

void StereoEnhancerProcessor::prepareToPlay (double sampleRate, int)
{
    enhancer.prepare (sampleRate);
}

void StereoEnhancerProcessor::releaseResources()
{
    enhancer.reset();
}

void StereoEnhancerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    enhancer.setWidth (widthPercent.load() * 0.01f);
    enhancer.setBassMonoHz (bassMonoHz.load());
    enhancer.setEnhance (enhancePercent.load() * 0.01f);

    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    enhancer.process (std::span<float> (buffer.getWritePointer (0), numSamples),
                      std::span<float> (buffer.getWritePointer (1), numSamples));
    correlation.store (enhancer.getCorrelation());

    const float output = outputDb.load();

    if (output != 0.0f)
    {
        const float gain = juce::Decibels::decibelsToGain (output);
        buffer.applyGain (0, 0, buffer.getNumSamples(), gain);
        buffer.applyGain (1, 0, buffer.getNumSamples(), gain);
    }
}

float StereoEnhancerProcessor::getCorrelation() const noexcept
{
    return correlation.load();
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription StereoEnhancerProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeStereoScene (getParameterState(), "width", [this] { return getCorrelation(); }); },
                   .sceneHeight = 170 },
                 { .title = TRANS ("Stereo"),
                   .controls = { ui::knob (widthId, TRANS ("0 %: mono. 100 %: unchanged. Above: wider, the difference between left and right gets louder")),
                                 ui::knob (bassMonoId, TRANS ("Below this frequency everything comes from the centre: the bass stays tight on every system")),
                                 ui::knob (enhanceId, TRANS ("Adds width to narrow or mono sources. Folded down to mono it disappears completely, the mono signal stays the original")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (outputId),
                                 ui::status ([this]
                                             {
                                                 const float value = getCorrelation();
                                                 return TRANS ("Correlation") + " " + (value >= 0.0f ? "+" : "") + juce::String (value, 2);
                                             }) } } } };
}
// clang-format on

} // namespace fk::plugins
