#include "fk/plugins/GraphicEqProcessor.h"

#include "fk/plugins/GraphicEqView.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto outputId = "output";
constexpr float rangeDb = 12.0f;
} // namespace

GraphicEqProcessor::GraphicEqProcessor (std::size_t numBands)
    : InternalPlugin (info (numBands), createLayout (numBands))
    , bandCount (numBands)
    , outputDb (parameter (outputId))
{
    for (std::size_t band = 0; band < bandCount; ++band)
        gains.push_back (&parameter (bandParameterId (band)));
}

InternalPlugin::Info GraphicEqProcessor::info (std::size_t bandCount)
{
    if (bandCount == 10)
        return { .name = "FK Graphic EQ 10", .category = "EQ", .uniqueId = 0x464b000d };

    return { .name = "FK Graphic EQ 30", .category = "EQ", .uniqueId = 0x464b000e };
}

juce::String GraphicEqProcessor::bandParameterId (std::size_t band)
{
    return "band" + juce::String (static_cast<int> (band) + 1);
}

juce::String GraphicEqProcessor::bandLabel (std::size_t bandCount, std::size_t band)
{
    const float hz = dsp::filters::GraphicEq::centreFrequency (bandCount, band);

    if (hz < 1000.0f)
        return juce::String (juce::roundToInt (std::floor (hz)));

    // 1000 → "1k", 1250 → "1k25", 12500 → "12k5": die Schreibweise auf den Geräten.
    const int thousands = static_cast<int> (hz) / 1000;
    const int rest = static_cast<int> (hz) % 1000;
    juce::String fraction = rest == 0 ? juce::String() : juce::String (rest).paddedLeft ('0', 3);

    while (fraction.endsWithChar ('0'))
        fraction = fraction.dropLastCharacters (1);

    return juce::String (thousands) + "k" + fraction;
}

juce::AudioProcessorValueTreeState::ParameterLayout GraphicEqProcessor::createLayout (std::size_t bandCount)
{
    using Attributes = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (std::size_t band = 0; band < bandCount; ++band)
        layout.add (
            std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { bandParameterId (band), 1 },
                                                         bandLabel (bandCount, band) + " Hz",
                                                         juce::NormalisableRange<float> (-rangeDb, rangeDb, 0.1f),
                                                         0.0f,
                                                         Attributes().withLabel ("dB")));

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { outputId, 1 },
                                                             TRANS ("Output"),
                                                             juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f),
                                                             0.0f,
                                                             Attributes().withLabel ("dB")));
    return layout;
}

void GraphicEqProcessor::prepareToPlay (double sampleRate, int)
{
    for (std::size_t band = 0; band < bandCount; ++band)
        equaliser.setGainDb (band, gains[band]->load());

    equaliser.prepare (sampleRate, bandCount);
}

void GraphicEqProcessor::releaseResources()
{
    equaliser.reset();
}

void GraphicEqProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    for (std::size_t band = 0; band < bandCount; ++band)
        equaliser.setGainDb (band, gains[band]->load());

    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    equaliser.process (std::span<float> (buffer.getWritePointer (0), numSamples),
                       std::span<float> (buffer.getWritePointer (1), numSamples));

    const float output = outputDb.load();

    if (output != 0.0f)
    {
        const float gain = juce::Decibels::decibelsToGain (output);
        buffer.applyGain (0, 0, buffer.getNumSamples(), gain);
        buffer.applyGain (1, 0, buffer.getNumSamples(), gain);
    }
}

ui::PanelDescription GraphicEqProcessor::describePanel()
{
    std::vector<juce::String> bandIds;

    for (std::size_t band = 0; band < bandCount; ++band)
        bandIds.push_back (bandParameterId (band));

    ui::PanelDescription description { .title = getName() };
    description.sections.push_back ({ .title = TRANS ("Bands"),
                                      .scene = [this] { return std::make_unique<GraphicEqView> (*this); },
                                      .sceneHeight = 220,
                                      .sceneParameterIds = std::move (bandIds) });
    description.sections.push_back (
        { .title = TRANS ("Output"),
          .controls = { ui::knob (outputId),
                        ui::action (TRANS ("Flat"),
                                    [this]
                                    {
                                        for (std::size_t band = 0; band < bandCount; ++band)
                                            if (auto* gain = parameters.getParameter (bandParameterId (band)))
                                                gain->setValueNotifyingHost (gain->getDefaultValue());
                                    }) } });
    return description;
}

} // namespace fk::plugins
