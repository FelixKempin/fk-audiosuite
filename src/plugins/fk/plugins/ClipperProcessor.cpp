#include "fk/plugins/ClipperProcessor.h"

#include "fk/plugins/ui/TransferView.h"

#include <algorithm>
#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto inputId = "input";
constexpr auto ceilingId = "ceiling";
constexpr auto softnessId = "softness";
constexpr auto oversamplingId = "oversampling";
constexpr auto outputId = "output";

constexpr std::array<int, 4> factors { 1, 2, 4, 8 };
} // namespace

ClipperProcessor::ClipperProcessor()
    : InternalPlugin (info(), createLayout())
    , inputDb (parameter (inputId))
    , ceilingDb (parameter (ceilingId))
    , softness (parameter (softnessId))
    , oversamplingChoice (parameter (oversamplingId))
    , outputDb (parameter (outputId))
{
}

InternalPlugin::Info ClipperProcessor::info()
{
    return { .name = "FK Clipper", .category = "Dynamik", .uniqueId = 0x464b0009 };
}

juce::AudioProcessorValueTreeState::ParameterLayout ClipperProcessor::createLayout()
{
    using Attributes = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { inputId, 1 },
                                                             TRANS ("Input"),
                                                             juce::NormalisableRange<float> (-12.0f, 24.0f, 0.1f),
                                                             0.0f,
                                                             Attributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ceilingId, 1 },
                                                             TRANS ("Ceiling"),
                                                             juce::NormalisableRange<float> (-24.0f, 0.0f, 0.1f),
                                                             -0.3f,
                                                             Attributes().withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { softnessId, 1 },
                                                             TRANS ("Softness"),
                                                             juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),
                                                             25.0f,
                                                             Attributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { oversamplingId, 1 },
                                                              TRANS ("Oversampling"),
                                                              juce::StringArray { TRANS ("Off"), "2x", "4x", "8x" },
                                                              2));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { outputId, 1 },
                                                             TRANS ("Output"),
                                                             juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f),
                                                             0.0f,
                                                             Attributes().withLabel ("dB")));
    return layout;
}

void ClipperProcessor::prepareToPlay (double, int samplesPerBlock)
{
    maxBlockSize = static_cast<std::size_t> (std::max (1, samplesPerBlock));
    latencySamples = 0;

    for (Channel& channel : channels)
    {
        for (std::size_t i = 0; i < numFactors; ++i)
        {
            channel.oversamplers[i].prepare (factors[i], maxBlockSize);
            latencySamples = std::max (latencySamples, channel.oversamplers[i].getLatencySamples());
        }

        channel.padding.prepare (latencySamples);
    }

    setLatencySamples (static_cast<int> (latencySamples));
}

void ClipperProcessor::releaseResources()
{
    for (Channel& channel : channels)
    {
        for (auto& oversampler : channel.oversamplers)
            oversampler.reset();

        channel.padding.reset();
    }
}

void ClipperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < static_cast<int> (numChannels) || maxBlockSize == 0)
        return;

    const float ceiling = ceilingDb.load();
    clipper.setCeilingDb (ceiling);
    clipper.setSoftness (softness.load() * 0.01f);

    const float inputGain = juce::Decibels::decibelsToGain (inputDb.load());
    const float outputGain = juce::Decibels::decibelsToGain (outputDb.load());
    const auto factorIndex = std::min (static_cast<std::size_t> (oversamplingChoice.load()), numFactors - 1);

    // Nach dem Umschalten beginnt die neue Stufe mit leerem Filterzustand statt mit altem Signal.
    if (factorIndex != lastFactorIndex)
    {
        for (Channel& channel : channels)
            channel.oversamplers[factorIndex].reset();

        lastFactorIndex = factorIndex;
    }

    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    float inputPeak = 0.0f;

    for (std::size_t c = 0; c < numChannels; ++c)
    {
        Channel& channel = channels[c];
        auto& oversampler = channel.oversamplers[factorIndex];
        const std::size_t padSamples = latencySamples - oversampler.getLatencySamples();
        float* const data = buffer.getWritePointer (static_cast<int> (c));

        // Der Host darf größere Blöcke schicken als angekündigt: in Stücken der vorbereiteten Größe arbeiten.
        for (std::size_t position = 0; position < numSamples; position += maxBlockSize)
        {
            const std::span<float> chunk { data + position, std::min (maxBlockSize, numSamples - position) };

            for (float& sample : chunk)
            {
                sample *= inputGain;
                inputPeak = std::max (inputPeak, std::abs (sample));
            }

            const std::span<float> high = oversampler.upsample (chunk);
            clipper.process (high);
            oversampler.downsample (chunk);

            for (float& sample : chunk)
                sample = channel.padding.pushAndRead (sample, padSamples) * outputGain;
        }
    }

    gainReductionDb.store (std::min (0.0f, ceiling - juce::Decibels::gainToDecibels (inputPeak, -120.0f)));
}

float ClipperProcessor::getGainReductionDb() const noexcept
{
    return gainReductionDb.load();
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription ClipperProcessor::describePanel()
{
    // Kennlinie mit Eingangspegel, Grenze und Softness; der Ausgangsregler verschiebt nur den Pegel.
    const auto transfer = [this] (float input)
    {
        dsp::nonlinear::Clipper curve;
        curve.setCeilingDb (ceilingDb.load());
        curve.setSoftness (softness.load() * 0.01f);
        return curve.processSample (juce::Decibels::decibelsToGain (inputDb.load()) * input);
    };

    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Curve"),
                   .scene =
                       [transfer]
                   {
                       return std::make_unique<ui::TransferView> (
                           transfer,
                           ui::TransferView::Axis { -1.0f, 1.0f, TRANS ("Input"), { -1.0f, 0.0f, 1.0f } },
                           ui::TransferView::Axis { -1.0f, 1.0f, TRANS ("Output"), { -1.0f, 0.0f, 1.0f } });
                   },
                   .sceneHeight = 180 },
                 { .title = TRANS ("Clipper"),
                   .controls = { ui::knob (inputId, TRANS ("Level into the clipper: more input, more clipping")),
                                 ui::knob (ceilingId, TRANS ("Peaks above this level are cut off")),
                                 ui::knob (softnessId,
                                           TRANS ("0 %: hard edge, loud and aggressive. Higher: rounded edge, fewer harsh overtones")),
                                 ui::gainReduction ([this] { return getGainReductionDb(); }) } },
                 { .title = TRANS ("Output"),
                   .controls = {
                       ui::knob (
                           oversamplingId,
                           TRANS ("Works at a higher sample rate so that overtones do not fold back as noise. With oversampling, peaks can exceed the ceiling slightly; Off keeps it exactly")),
                       ui::knob (outputId) } } } };
}

// clang-format on

} // namespace fk::plugins
