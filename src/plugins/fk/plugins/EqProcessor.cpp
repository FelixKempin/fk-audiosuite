#include "fk/plugins/EqProcessor.h"

#include "fk/plugins/EqBandStrip.h"
#include "fk/plugins/EqView.h"
#include "fk/plugins/i18n/Text.h"

#include <span>

namespace fk::plugins
{

namespace
{
using dsp::filters::ParametricEq;

constexpr auto highPassOnId = "hpOn";
constexpr auto highPassFreqId = "hpFreq";
constexpr auto highPassSlopeId = "hpSlope";
constexpr auto lowPassOnId = "lpOn";
constexpr auto lowPassFreqId = "lpFreq";
constexpr auto lowPassSlopeId = "lpSlope";
constexpr auto outputId = "output";

/// Präfix der Parameter-IDs und Werkswerte je Band. Die ersten vier sind die Bänder des früheren
/// 4-Band-EQ mit ihren alten IDs und Typen.
struct BandDefaults
{
    const char* idPrefix;
    ParametricEq::BandType type;
    float frequencyHz;
};

// In der Reihenfolge der Anzeige (Band 1 bis 8, nach Werksfrequenz aufsteigend).
constexpr std::array<BandDefaults, EqProcessor::numBands> bandDefaults { {
    { "band5", ParametricEq::BandType::bell, 60.0f },
    { "low", ParametricEq::BandType::lowShelf, 100.0f },
    { "band6", ParametricEq::BandType::bell, 250.0f },
    { "lowMid", ParametricEq::BandType::bell, 400.0f },
    { "band7", ParametricEq::BandType::bell, 1000.0f },
    { "highMid", ParametricEq::BandType::bell, 2500.0f },
    { "band8", ParametricEq::BandType::bell, 5000.0f },
    { "high", ParametricEq::BandType::highShelf, 8000.0f },
} };

/// Die Bänder des früheren 4-Band-EQ und die neu hinzugekommenen, als Indizes in bandDefaults.
constexpr std::array<std::size_t, 4> formerBands { 1, 3, 5, 7 };
constexpr std::array<std::size_t, 4> addedBands { 0, 2, 4, 6 };

constexpr std::array<int, 3> slopes { 12, 24, 48 };

juce::String bandId (std::size_t band, const char* suffix)
{
    return juce::String (bandDefaults[band].idPrefix) + suffix;
}

juce::NormalisableRange<float> frequencyRange()
{
    // Logarithmisch: Die Mitte des Reglers liegt bei etwa 630 Hz, wie Musiker es erwarten.
    // Schrittweite 1 Hz, damit Anzeige und Eingabe ganze Hertz zeigen statt 99.9999924.
    juce::NormalisableRange<float> range (20.0f, 20000.0f, 1.0f);
    range.setSkewForCentre (630.0f);
    return range;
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

std::unique_ptr<juce::AudioParameterChoice> slopeParameter (const char* id, const juce::String& name)
{
    return std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { id, 1 }, name, juce::StringArray { "12 dB/Oct", "24 dB/Oct", "48 dB/Oct" }, 0);
}

int slopeFor (float choice) noexcept
{
    return slopes[std::min (static_cast<std::size_t> (choice), slopes.size() - 1)];
}
} // namespace

EqProcessor::EqProcessor()
    : InternalPlugin (info(), createLayout())
    , outputDb (parameter (outputId))
{
    highPassParameters = { &parameter (highPassOnId), &parameter (highPassFreqId), &parameter (highPassSlopeId) };
    lowPassParameters = { &parameter (lowPassOnId), &parameter (lowPassFreqId), &parameter (lowPassSlopeId) };

    for (std::size_t band = 0; band < numBands; ++band)
        bandParameters[band] = { &parameter (bandId (band, "On")),   &parameter (bandId (band, "Type")),
                                 &parameter (bandId (band, "Mode")), &parameter (bandId (band, "Freq")),
                                 &parameter (bandId (band, "Gain")), &parameter (bandId (band, "Q")) };
}

InternalPlugin::Info EqProcessor::info()
{
    return { "FK EQ", "EQ", 0x464b0002 };
}

juce::AudioProcessorValueTreeState::ParameterLayout EqProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto bandName = [] (std::size_t band)
    { return i18n::format (TRANS ("Band {number}"), { { "number", juce::String (static_cast<int> (band) + 1) } }); };

    // Die Parameter des früheren 4-Band-EQ, in ihrer alten Reihenfolge.
    layout.add (
        std::make_unique<juce::AudioParameterBool> (juce::ParameterID { highPassOnId, 1 }, TRANS ("HP On"), false));
    layout.add (floatParameter (highPassFreqId, TRANS ("HP Freq"), { 20.0f, 1000.0f, 1.0f, 0.4f }, 80.0f, "Hz"));

    const auto addCore = [&layout, &bandName] (std::size_t band)
    {
        const auto name = bandName (band);
        layout.add (floatParameter (bandId (band, "Freq"),
                                    i18n::format (TRANS ("{band} Freq"), { { "band", name } }),
                                    frequencyRange(),
                                    bandDefaults[band].frequencyHz,
                                    "Hz"));
        layout.add (floatParameter (bandId (band, "Gain"),
                                    i18n::format (TRANS ("{band} Gain"), { { "band", name } }),
                                    { -18.0f, 18.0f, 0.1f },
                                    0.0f,
                                    "dB"));
        layout.add (floatParameter (bandId (band, "Q"),
                                    i18n::format (TRANS ("{band} Q"), { { "band", name } }),
                                    { 0.1f, 10.0f, 0.01f, 0.5f },
                                    0.707f,
                                    ""));
    };

    const auto addExtras = [&layout, &bandName] (std::size_t band)
    {
        const auto name = bandName (band);
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { bandId (band, "Type"), 1 },
            i18n::format (TRANS ("{band} Type"), { { "band", name } }),
            juce::StringArray { TRANS ("Bell"), TRANS ("Low Shelf"), TRANS ("High Shelf"), TRANS ("Notch") },
            static_cast<int> (bandDefaults[band].type)));
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { bandId (band, "Mode"), 1 },
            i18n::format (TRANS ("{band} Mode"), { { "band", name } }),
            juce::StringArray { TRANS ("Stereo"), TRANS ("Mid"), TRANS ("Side") },
            0));
        layout.add (
            std::make_unique<juce::AudioParameterBool> (juce::ParameterID { bandId (band, "On"), 1 },
                                                        i18n::format (TRANS ("{band} On"), { { "band", name } }),
                                                        true));
    };

    for (const std::size_t band : formerBands)
        addCore (band);

    // Später hinzugekommen (hinten angefügt): Typ, Mitte/Seite und Schalter je Band, vier weitere
    // Bänder, Flankensteilheit, Tiefpass, Ausgang.
    for (const std::size_t band : formerBands)
        addExtras (band);

    for (const std::size_t band : addedBands)
    {
        addCore (band);
        addExtras (band);
    }

    layout.add (slopeParameter (highPassSlopeId, TRANS ("HP Slope")));
    layout.add (
        std::make_unique<juce::AudioParameterBool> (juce::ParameterID { lowPassOnId, 1 }, TRANS ("LP On"), false));
    layout.add (floatParameter (lowPassFreqId, TRANS ("LP Freq"), { 1000.0f, 20000.0f, 1.0f, 0.4f }, 18000.0f, "Hz"));
    layout.add (slopeParameter (lowPassSlopeId, TRANS ("LP Slope")));
    layout.add (floatParameter (outputId, TRANS ("Output"), { -24.0f, 24.0f, 0.1f }, 0.0f, "dB"));
    return layout;
}

dsp::filters::ParametricEq::Settings EqProcessor::readSettings() const noexcept
{
    ParametricEq::Settings settings;
    settings.highPass = { .enabled = highPassParameters.enabled->load() > 0.5f,
                          .frequencyHz = highPassParameters.frequencyHz->load(),
                          .slopeDb = slopeFor (highPassParameters.slope->load()) };
    settings.lowPass = { .enabled = lowPassParameters.enabled->load() > 0.5f,
                         .frequencyHz = lowPassParameters.frequencyHz->load(),
                         .slopeDb = slopeFor (lowPassParameters.slope->load()) };

    for (std::size_t band = 0; band < numBands; ++band)
    {
        const BandParameters& values = bandParameters[band];
        settings.bands[band] = {
            .enabled = values.enabled->load() > 0.5f,
            .type = static_cast<ParametricEq::BandType> (std::clamp (static_cast<int> (values.type->load()), 0, 3)),
            .placement =
                static_cast<ParametricEq::Placement> (std::clamp (static_cast<int> (values.placement->load()), 0, 2)),
            .frequencyHz = values.frequencyHz->load(),
            .gainDb = values.gainDb->load(),
            .q = values.q->load()
        };
    }

    return settings;
}

void EqProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate.store (sampleRate);
    spectrumAnalyser.prepare (sampleRate);
    equaliser.setSettings (readSettings());
    equaliser.prepare (sampleRate);
}

void EqProcessor::releaseResources()
{
    equaliser.reset();
}

void EqProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    equaliser.setSettings (readSettings());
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

    spectrumAnalyser.push (buffer); // Ausgangssignal, damit Spektrum und Kurve zusammenpassen
}

std::vector<EqProcessor::BandDescription> EqProcessor::describeBands()
{
    std::vector<BandDescription> result;
    result.push_back ({ .frequencyId = highPassFreqId, .shortLabel = "HP", .enabledId = highPassOnId });

    for (std::size_t band = 0; band < numBands; ++band)
        result.push_back ({ .frequencyId = bandId (band, "Freq"),
                            .gainId = bandId (band, "Gain"),
                            .qId = bandId (band, "Q"),
                            .shortLabel = juce::String (static_cast<int> (band) + 1),
                            .typeId = bandId (band, "Type"),
                            .placementId = bandId (band, "Mode"),
                            .enabledId = bandId (band, "On") });

    result.push_back ({ .frequencyId = lowPassFreqId, .shortLabel = "LP", .enabledId = lowPassOnId });
    return result;
}

float EqProcessor::getMagnitudeDb (float frequencyHz) const
{
    return static_cast<float> (ParametricEq::magnitudeDb (
               readSettings(), static_cast<double> (frequencyHz), currentSampleRate.load())) +
           outputDb.load();
}

analysis::SpectrumAnalyser& EqProcessor::getSpectrumAnalyser() noexcept
{
    return spectrumAnalyser;
}

juce::Value& EqProcessor::getSelectedBand() noexcept
{
    return selectedBand;
}

ui::PanelDescription EqProcessor::describePanel()
{
    ui::PanelDescription description { .title = info().name };

    // Die Szene oben: Spektrum, Kurve, Griffe. Darunter die Regler des gewählten Bandes: der genaue Weg.
    // Die Fabriken fangen this: Der Editor lebt nie länger als sein Prozessor (JUCE-Vertrag).
    description.sections.push_back ({ .title = TRANS ("Frequency response"),
                                      .scene = [this] { return std::make_unique<EqView> (*this); },
                                      .sceneHeight = 240 });
    std::vector<juce::String> bandParameterIds;

    for (std::size_t band = 0; band < numBands; ++band)
        for (const char* suffix : { "On", "Type", "Mode", "Freq", "Gain", "Q" })
            bandParameterIds.push_back (bandId (band, suffix));

    description.sections.push_back ({ .title = TRANS ("Bands"),
                                      .scene = [this] { return std::make_unique<EqBandStrip> (*this); },
                                      .sceneHeight = EqBandStrip::preferredHeight,
                                      .sceneParameterIds = std::move (bandParameterIds) });
    description.sections.push_back (
        { .title = TRANS ("High-pass"),
          .controls = { ui::knob (highPassOnId), ui::knob (highPassFreqId), ui::knob (highPassSlopeId) } });
    description.sections.push_back (
        { .title = TRANS ("Low-pass"),
          .controls = { ui::knob (lowPassOnId), ui::knob (lowPassFreqId), ui::knob (lowPassSlopeId) } });
    description.sections.push_back ({ .title = TRANS ("Output"), .controls = { ui::knob (outputId) } });
    return description;
}

} // namespace fk::plugins
