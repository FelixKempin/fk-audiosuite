#include "fk/plugins/MultibandCompressorProcessor.h"

#include "fk/plugins/MultibandView.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto sidechainId = "sidechain";
constexpr auto outputId = "output";
constexpr std::size_t bandCount = 4;

/// Je Band: Präfix der Parameter-IDs, Name, Werkswerte. Tiefe Bänder regeln langsamer.
struct BandDefinition
{
    const char* prefix;
    const char* name;
    float attackMs;
    float releaseMs;
};

constexpr std::array<BandDefinition, bandCount> bandDefinitions { {
    { "low", NEEDS_TRANS ("Low"), 30.0f, 200.0f },
    { "lowMid", NEEDS_TRANS ("Low Mid"), 15.0f, 150.0f },
    { "highMid", NEEDS_TRANS ("High Mid"), 10.0f, 100.0f },
    { "high", NEEDS_TRANS ("High"), 5.0f, 80.0f },
} };

constexpr std::array<float, bandCount - 1> defaultCrossovers { 120.0f, 1000.0f, 6000.0f };

juce::String bandId (std::size_t band, const char* suffix)
{
    return juce::String (bandDefinitions[band].prefix) + suffix;
}

juce::String crossoverId (std::size_t index)
{
    return "xover" + juce::String (static_cast<int> (index) + 1);
}

std::unique_ptr<juce::AudioParameterFloat> floatParameter (const juce::String& id,
                                                           const juce::String& name,
                                                           juce::NormalisableRange<float> range,
                                                           float value,
                                                           const char* unit)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, range, value, juce::AudioParameterFloatAttributes().withLabel (unit));
}
} // namespace

MultibandCompressorProcessor::MultibandCompressorProcessor()
    : InternalPlugin (info(), createLayout())
    , externalSidechain (parameter (sidechainId))
    , outputDb (parameter (outputId))
{
    for (std::size_t i = 0; i < crossoverHz.size(); ++i)
        crossoverHz[i] = &parameter (crossoverId (i));

    for (std::size_t band = 0; band < numBands; ++band)
        bandParameters[band] = { &parameter (bandId (band, "Threshold")), &parameter (bandId (band, "Ratio")),
                                 &parameter (bandId (band, "Attack")),    &parameter (bandId (band, "Release")),
                                 &parameter (bandId (band, "Gain")),      &parameter (bandId (band, "Solo")),
                                 &parameter (bandId (band, "Bypass")) };
}

InternalPlugin::Info MultibandCompressorProcessor::info()
{
    return { .name = "FK Multiband Compressor", .category = "Dynamik", .uniqueId = 0x464b000b, .hasSidechain = true };
}

juce::AudioProcessorValueTreeState::ParameterLayout MultibandCompressorProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (std::size_t i = 0; i < defaultCrossovers.size(); ++i)
        layout.add (floatParameter (crossoverId (i),
                                    TRANS ("Crossover") + " " + juce::String (static_cast<int> (i) + 1),
                                    { 30.0f, 16000.0f, 1.0f, 0.3f },
                                    defaultCrossovers[i],
                                    "Hz"));

    for (std::size_t band = 0; band < bandCount; ++band)
    {
        const juce::String name = juce::translate (bandDefinitions[band].name) + " ";
        const auto& definition = bandDefinitions[band];
        layout.add (floatParameter (
            bandId (band, "Threshold"), name + TRANS ("Threshold"), { -60.0f, 0.0f, 0.1f }, -20.0f, "dB"));
        layout.add (
            floatParameter (bandId (band, "Ratio"), name + TRANS ("Ratio"), { 1.0f, 20.0f, 0.1f, 0.4f }, 3.0f, ":1"));
        layout.add (floatParameter (
            bandId (band, "Attack"), name + TRANS ("Attack"), { 0.1f, 200.0f, 0.1f, 0.3f }, definition.attackMs, "ms"));
        layout.add (floatParameter (bandId (band, "Release"),
                                    name + TRANS ("Release"),
                                    { 5.0f, 2000.0f, 1.0f, 0.3f },
                                    definition.releaseMs,
                                    "ms"));
        layout.add (floatParameter (bandId (band, "Gain"), name + TRANS ("Gain"), { -12.0f, 12.0f, 0.1f }, 0.0f, "dB"));
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { bandId (band, "Solo"), 1 }, name + TRANS ("Solo"), false));
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { bandId (band, "Bypass"), 1 }, name + TRANS ("Bypass"), false));
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { sidechainId, 1 }, TRANS ("Ext. Sidechain"), false));
    layout.add (floatParameter (outputId, TRANS ("Output"), { -24.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    return layout;
}

void MultibandCompressorProcessor::prepareToPlay (double sampleRate, int)
{
    compressor.prepare (sampleRate);
    spectrumAnalyser.prepare (sampleRate);
    lastCrossovers = {};
}

void MultibandCompressorProcessor::releaseResources()
{
    compressor.reset();
}

void MultibandCompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    // Trennfrequenzen nur bei Änderung neu rechnen (Koeffizienten kosten Sinus und Kosinus).
    std::array<float, numBands - 1> crossovers {};

    for (std::size_t i = 0; i < crossovers.size(); ++i)
        crossovers[i] = crossoverHz[i]->load();

    if (crossovers != lastCrossovers)
    {
        compressor.setCrossovers (crossovers);
        lastCrossovers = crossovers;
    }

    for (std::size_t band = 0; band < numBands; ++band)
    {
        const BandParameters& values = bandParameters[band];
        compressor.setBand (band,
                            { .thresholdDb = values.thresholdDb->load(),
                              .ratio = values.ratio->load(),
                              .attackMs = values.attackMs->load(),
                              .releaseMs = values.releaseMs->load(),
                              .makeupDb = values.gainDb->load(),
                              .solo = values.solo->load() > 0.5f,
                              .bypass = values.bypass->load() > 0.5f });
    }

    const auto numSamples = static_cast<std::size_t> (buffer.getNumSamples());
    const std::span<float> left (buffer.getWritePointer (0), numSamples);
    const std::span<float> right (buffer.getWritePointer (1), numSamples);

    if (auto sidechain = externalSidechain.load() > 0.5f ? sidechainOf (buffer) : std::nullopt)
        compressor.process (left,
                            right,
                            std::span<const float> (sidechain->getReadPointer (0), numSamples),
                            std::span<const float> (sidechain->getReadPointer (1), numSamples));
    else
        compressor.process (left, right);

    for (std::size_t band = 0; band < numBands; ++band)
        bandReductionDb[band].store (compressor.getBandReductionDb (band));

    const float output = outputDb.load();

    if (output != 0.0f)
    {
        buffer.applyGain (0, 0, buffer.getNumSamples(), juce::Decibels::decibelsToGain (output));
        buffer.applyGain (1, 0, buffer.getNumSamples(), juce::Decibels::decibelsToGain (output));
    }

    spectrumAnalyser.push (buffer); // Ausgang, damit man sieht, was die Bänder übrig lassen
}

juce::String MultibandCompressorProcessor::crossoverParameterId (std::size_t index)
{
    return crossoverId (index);
}

juce::String MultibandCompressorProcessor::bandParameterId (std::size_t band, const char* suffix)
{
    return bandId (std::min (band, numBands - 1), suffix);
}

const char* MultibandCompressorProcessor::bandName (std::size_t band)
{
    return bandDefinitions[std::min (band, numBands - 1)].name;
}

float MultibandCompressorProcessor::getBandReductionDb (std::size_t band) const noexcept
{
    return bandReductionDb[std::min (band, numBands - 1)].load();
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription MultibandCompressorProcessor::describePanel()
{
    ui::PanelDescription panel { .title = info().name, .sections = {} };

    // Die Szene bedient Trennfrequenzen, Schwellen, Solo und Bypass auch selbst; ihre Regler
    // stehen zusätzlich in den Abschnitten darunter.
    panel.sections.push_back ({ .title = TRANS ("Bands"),
                                .controls = {},
                                .scene = [this] { return std::make_unique<MultibandView> (*this); },
                                .sceneHeight = 240 });

    panel.sections.push_back (
        { .title = TRANS ("Crossover"),
          .controls = { ui::namedKnob (crossoverId (0), TRANS ("Split 1")),
                        ui::namedKnob (crossoverId (1), TRANS ("Split 2")),
                        ui::namedKnob (crossoverId (2), TRANS ("Split 3")),
                        ui::knob (sidechainId, TRANS ("Each band measures its own range of another track. Source: right-click the insert slot, then Sidechain source")),
                        ui::knob (outputId) } });

    for (std::size_t band = 0; band < numBands; ++band)
        panel.sections.push_back (
            { .title = juce::translate (bandDefinitions[band].name),
              .controls = { ui::namedKnob (bandId (band, "Threshold"), TRANS ("Threshold")),
                            ui::namedKnob (bandId (band, "Ratio"), TRANS ("Ratio")),
                            ui::namedKnob (bandId (band, "Attack"), TRANS ("Attack")),
                            ui::namedKnob (bandId (band, "Release"), TRANS ("Release")),
                            ui::namedKnob (bandId (band, "Gain"), TRANS ("Gain")),
                            ui::namedKnob (bandId (band, "Solo"), TRANS ("Solo")),
                            ui::namedKnob (bandId (band, "Bypass"), TRANS ("Bypass")),
                            ui::gainReduction ([this, band] { return getBandReductionDb (band); }) } });

    return panel;
}
// clang-format on

} // namespace fk::plugins
