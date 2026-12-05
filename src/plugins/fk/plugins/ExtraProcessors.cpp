#include "fk/plugins/ExtraProcessors.h"

#include "fk/plugins/ParameterHelpers.h"
#include "fk/plugins/ui/PluginTheme.h"
#include "fk/plugins/ui/Scenes.h"
#include "fk/plugins/ui/SpectrumCurveView.h"
#include "fk/plugins/ui/TransferView.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto thresholdId = "threshold";
constexpr auto ratioId = "ratio";
constexpr auto rangeId = "range";
constexpr auto attackId = "attack";
constexpr auto releaseId = "release";
constexpr auto sidechainId = "sidechain";
constexpr auto speedId = "speed";
constexpr auto driveId = "drive";
constexpr auto depthId = "depth";
constexpr auto balanceId = "balance";
constexpr auto widthId = "width";
constexpr auto mixId = "mix";
constexpr auto semitonesId = "semitones";
constexpr auto centsId = "cents";
constexpr auto grainId = "grain";
constexpr auto feedbackId = "feedback";
constexpr auto enabledId = "on";
constexpr auto typeId = "type";
constexpr auto frequencyId = "frequency";
constexpr auto levelId = "level";
constexpr auto sweepId = "sweep";
constexpr auto preDelayId = "predelay";
constexpr auto lowCutId = "lowcut";
constexpr auto highCutId = "highcut";
constexpr auto impulseFileProperty = "impulseFile";

juce::String dynamicBandId (std::size_t band, const char* suffix)
{
    return "band" + juce::String (static_cast<int> (band) + 1) + suffix;
}

constexpr std::array<float, 4> dynamicBandFrequencies { 120.0f, 500.0f, 3000.0f, 8000.0f };

/// Die Parameter des Channel Strip in der Reihenfolge des Layouts.
enum StripParameter : std::size_t
{
    gateOn,
    gateThreshold,
    gateRelease,
    compOn,
    compThreshold,
    compRatio,
    compAttack,
    compRelease,
    compMakeup,
    eqOn,
    eqHighPassOn,
    eqHighPassFreq,
    eqLowFreq,
    eqLowGain,
    eqLowMidFreq,
    eqLowMidGain,
    eqHighMidFreq,
    eqHighMidGain,
    eqHighFreq,
    eqHighGain,
    satOn,
    satDrive,
    limiterOn,
    limiterCeiling,
    stripOutput,
    stripParameterCount
};

constexpr std::array<const char*, stripParameterCount> stripIds {
    "gateOn",       "gateThreshold", "gateRelease",   "compOn",        "compThreshold", "compRatio",  "compAttack",
    "compRelease",  "compMakeup",    "eqOn",          "eqHpOn",        "eqHpFreq",      "eqLowFreq",  "eqLowGain",
    "eqLowMidFreq", "eqLowMidGain",  "eqHighMidFreq", "eqHighMidGain", "eqHighFreq",    "eqHighGain", "satOn",
    "satDrive",     "limOn",         "limCeiling",    "output"
};

juce::NormalisableRange<float> frequencyRange()
{
    juce::NormalisableRange<float> range (20.0f, 20000.0f, 1.0f);
    range.setSkewForCentre (630.0f);
    return range;
}
} // namespace

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off

// ---------------------------------------------------------------------------------------------
// FK Expander

ExpanderProcessor::ExpanderProcessor()
    : InternalPlugin (info(), createLayout())
    , thresholdDb (parameter (thresholdId)), ratio (parameter (ratioId)), rangeDb (parameter (rangeId))
    , attackMs (parameter (attackId)), releaseMs (parameter (releaseId)), externalSidechain (parameter (sidechainId))
{
}

InternalPlugin::Info ExpanderProcessor::info()
{
    return { .name = "FK Expander", .category = "Dynamik", .uniqueId = 0x464b001c, .hasSidechain = true };
}

juce::AudioProcessorValueTreeState::ParameterLayout ExpanderProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (thresholdId, TRANS ("Threshold"), { -80.0f, 0.0f, 0.1f }, -40.0f, "dB"));
    layout.add (floatParameter (ratioId, TRANS ("Ratio"), { 1.0f, 10.0f, 0.1f, 0.5f }, 2.0f, ":1"));
    layout.add (floatParameter (rangeId, TRANS ("Range"), { 0.0f, 80.0f, 0.1f }, 40.0f, "dB"));
    layout.add (floatParameter (attackId, TRANS ("Attack"), { 0.1f, 100.0f, 0.1f, 0.4f }, 2.0f, "ms"));
    layout.add (floatParameter (releaseId, TRANS ("Release"), { 10.0f, 2000.0f, 1.0f, 0.4f }, 150.0f, "ms"));
    layout.add (boolParameter (sidechainId, TRANS ("Ext. Sidechain"), false));
    return layout;
}

void ExpanderProcessor::prepareToPlay (double sampleRate, int) { expander.prepare (sampleRate); }
void ExpanderProcessor::releaseResources() { expander.reset(); }

void ExpanderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    expander.setThresholdDb (thresholdDb.load());
    expander.setRatio (ratio.load());
    expander.setRangeDb (rangeDb.load());
    expander.setAttackMs (attackMs.load());
    expander.setReleaseMs (releaseMs.load());

    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    const std::span<float> left (buffer.getWritePointer (0), count);
    const std::span<float> right (buffer.getWritePointer (1), count);

    if (auto sidechain = externalSidechain.load() > 0.5f ? sidechainOf (buffer) : std::nullopt)
        expander.process (left, right, { sidechain->getReadPointer (0), count }, { sidechain->getReadPointer (1), count });
    else
        expander.process (left, right);

    gainReductionDb.store (expander.getCurrentGainReductionDb());
}

float ExpanderProcessor::getGainReductionDb() const noexcept { return gainReductionDb.load(); }

ui::PanelDescription ExpanderProcessor::describePanel()
{
    const auto transfer = [this] (float inputDb)
    {
        dsp::dynamics::Expander curve;
        curve.setThresholdDb (thresholdDb.load());
        curve.setRatio (ratio.load());
        curve.setRangeDb (rangeDb.load());
        return inputDb + curve.computeGainReductionDb (inputDb);
    };

    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Curve"),
                   .scene = [transfer]
                   {
                       return std::make_unique<ui::TransferView> (
                           transfer,
                           ui::TransferView::Axis { -80.0f, 0.0f, TRANS ("Input dB"), { -60.0f, -40.0f, -20.0f } },
                           ui::TransferView::Axis { -80.0f, 0.0f, TRANS ("Output dB"), { -60.0f, -40.0f, -20.0f } });
                   },
                   .sceneHeight = 180 },
                 { .title = TRANS ("Expander"),
                   .controls = { ui::knob (thresholdId, TRANS ("Below this level the signal is pushed down")),
                                 ui::knob (ratioId, TRANS ("How strongly: 2 doubles every dB below the threshold, high values work like a gate")),
                                 ui::knob (rangeId, TRANS ("Largest reduction: a small range keeps some of the room")),
                                 ui::gainReduction ([this] { return getGainReductionDb(); }) } },
                 { .title = TRANS ("Time"),
                   .controls = { ui::knob (attackId, TRANS ("How fast it opens when the signal comes back")),
                                 ui::knob (releaseId, TRANS ("How fast it pushes down after the signal ends")),
                                 ui::knob (sidechainId, TRANS ("Measure the level of another track. Source: right-click the insert slot, then Sidechain source")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Dynamic EQ

DynamicEqProcessor::DynamicEqProcessor()
    : InternalPlugin (info(), createLayout())
{
    for (std::size_t band = 0; band < numBands; ++band)
        bandParameters[band] = { &parameter (dynamicBandId (band, "On")), &parameter (dynamicBandId (band, "Freq")),
                                 &parameter (dynamicBandId (band, "Q")), &parameter (dynamicBandId (band, "Gain")),
                                 &parameter (dynamicBandId (band, "Threshold")), &parameter (dynamicBandId (band, "Range")) };
}

InternalPlugin::Info DynamicEqProcessor::info()
{
    return { .name = "FK Dynamic EQ", .category = "EQ", .uniqueId = 0x464b001d };
}

juce::AudioProcessorValueTreeState::ParameterLayout DynamicEqProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (std::size_t band = 0; band < numBands; ++band)
    {
        const juce::String name = TRANS ("Band") + " " + juce::String (static_cast<int> (band) + 1) + " ";
        layout.add (boolParameter (dynamicBandId (band, "On"), name + TRANS ("On"), true));
        layout.add (floatParameter (dynamicBandId (band, "Freq"), name + TRANS ("Freq"), frequencyRange(), dynamicBandFrequencies[band], "Hz"));
        layout.add (floatParameter (dynamicBandId (band, "Q"), name + "Q", { 0.3f, 10.0f, 0.01f, 0.5f }, 1.5f, ""));
        layout.add (floatParameter (dynamicBandId (band, "Gain"), name + TRANS ("Gain"), { -18.0f, 18.0f, 0.1f }, 0.0f, "dB"));
        layout.add (floatParameter (dynamicBandId (band, "Threshold"), name + TRANS ("Threshold"), { -60.0f, 0.0f, 0.1f }, -24.0f, "dB"));
        layout.add (floatParameter (dynamicBandId (band, "Range"), name + TRANS ("Range"), { -18.0f, 18.0f, 0.1f }, 0.0f, "dB"));
    }

    return layout;
}

void DynamicEqProcessor::prepareToPlay (double sampleRate, int)
{
    equaliser.prepare (sampleRate);
    spectrumAnalyser.prepare (sampleRate);
}
void DynamicEqProcessor::releaseResources() { equaliser.reset(); }

void DynamicEqProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    for (std::size_t band = 0; band < numBands; ++band)
    {
        const BandParameters& values = bandParameters[band];
        equaliser.setBand (band, { .enabled = values.enabled->load() > 0.5f,
                                   .frequencyHz = values.frequencyHz->load(),
                                   .q = values.q->load(),
                                   .gainDb = values.gainDb->load(),
                                   .thresholdDb = values.thresholdDb->load(),
                                   .rangeDb = values.rangeDb->load() });
    }

    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    equaliser.process ({ buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count });

    for (std::size_t band = 0; band < numBands; ++band)
        dynamicGainDb[band].store (equaliser.getDynamicGainDb (band));

    spectrumAnalyser.push (buffer); // für die Grafik
}

float DynamicEqProcessor::getDynamicGainDb (std::size_t band) const noexcept
{
    return dynamicGainDb[std::min (band, numBands - 1)].load();
}

ui::PanelDescription DynamicEqProcessor::describePanel()
{
    ui::PanelDescription panel { .title = info().name, .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this]
                   {
                       // Kurve: Glocke je Band aus Gain plus dem, was das Band gerade dynamisch dazutut.
                       auto& state = getParameterState();
                       const std::array<juce::Colour, 4> colours { ui::theme::accent, ui::theme::meterLow, ui::theme::meterMid, ui::theme::meterHigh };
                       std::vector<ui::SpectrumCurveView::Handle> handles;

                       for (std::size_t band = 0; band < numBands; ++band)
                       {
                           const auto prefix = "band" + juce::String (static_cast<int> (band) + 1);
                           handles.push_back ({ state.getParameter (prefix + "Freq"), state.getParameter (prefix + "Gain"), state.getParameter (prefix + "Q"), colours[band], juce::String (static_cast<int> (band) + 1) });
                       }

                       return std::make_unique<ui::SpectrumCurveView> (
                           spectrumAnalyser,
                           [this] (float hz)
                           {
                               float db = 0.0f;

                               for (std::size_t band = 0; band < numBands; ++band)
                                   if (bandParameters[band].enabled->load() > 0.5f)
                                       db += ui::bellDb (hz, bandParameters[band].frequencyHz->load(), bandParameters[band].gainDb->load() + getDynamicGainDb (band), bandParameters[band].q->load());

                               return db;
                           },
                           handles);
                   },
                   .sceneHeight = 220 },} };

    for (std::size_t band = 0; band < numBands; ++band)
        panel.sections.push_back (
            { .title = TRANS ("Band") + " " + juce::String (static_cast<int> (band) + 1),
              .controls = { ui::namedKnob (dynamicBandId (band, "On"), TRANS ("On")),
                            ui::namedKnob (dynamicBandId (band, "Freq"), TRANS ("Freq")),
                            ui::namedKnob (dynamicBandId (band, "Q"), "Q"),
                            ui::namedKnob (dynamicBandId (band, "Gain"), TRANS ("Gain")),
                            ui::namedKnob (dynamicBandId (band, "Threshold"), TRANS ("Threshold")),
                            ui::namedKnob (dynamicBandId (band, "Range"), TRANS ("Range")),
                            // Die Anzeige zeigt den Betrag des dynamischen Anteils, ob er hebt oder senkt.
                            ui::gainReduction ([this, band] { return -std::abs (getDynamicGainDb (band)); }) } });

    return panel;
}

// ---------------------------------------------------------------------------------------------
// FK Rotary

RotaryProcessor::RotaryProcessor()
    : InternalPlugin (info(), createLayout())
    , speed (parameter (speedId)), driveDb (parameter (driveId)), depth (parameter (depthId))
    , balance (parameter (balanceId)), width (parameter (widthId)), mix (parameter (mixId))
{
}

InternalPlugin::Info RotaryProcessor::info()
{
    return { .name = "FK Rotary", .category = "Modulation", .uniqueId = 0x464b001e };
}

juce::AudioProcessorValueTreeState::ParameterLayout RotaryProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (choiceParameter (speedId, TRANS ("Speed"), { TRANS ("Stop"), TRANS ("Slow"), TRANS ("Fast") }, 1));
    layout.add (floatParameter (driveId, TRANS ("Drive"), { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    layout.add (percentParameter (depthId, TRANS ("Depth"), 70.0f));
    layout.add (percentParameter (balanceId, TRANS ("Horn / Drum"), 50.0f));
    layout.add (percentParameter (widthId, TRANS ("Width"), 100.0f));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 100.0f));
    return layout;
}

void RotaryProcessor::prepareToPlay (double sampleRate, int)
{
    rotary.setSpeed (static_cast<dsp::modulation::RotarySpeaker::Speed> (std::clamp (static_cast<int> (speed.load()), 0, 2)));
    rotary.prepare (sampleRate);
}

void RotaryProcessor::releaseResources() { rotary.reset(); }

void RotaryProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    rotary.setSpeed (static_cast<dsp::modulation::RotarySpeaker::Speed> (std::clamp (static_cast<int> (speed.load()), 0, 2)));
    rotary.setDriveDb (driveDb.load());
    rotary.setDepth (depth.load() * 0.01f);
    rotary.setBalance (balance.load() * 0.01f);
    rotary.setWidth (width.load() * 0.01f);
    rotary.setMix (mix.load() * 0.01f);
    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    rotary.process ({ buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count });
    hornRateHz.store (rotary.getHornRateHz());
}

ui::PanelDescription RotaryProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeRotorScene ([this] { return hornRateHz.load(); }); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Rotor"),
                   .controls = { ui::knob (speedId, TRANS ("Slow (chorale) or fast (tremolo). On switching, the light horn follows quickly and the heavy drum slowly")),
                                 ui::status ([this] { return juce::String (hornRateHz.load(), 1) + " Hz"; }) } },
                 { .title = TRANS ("Cabinet"),
                   .controls = { ui::knob (driveId, TRANS ("The tube amplifier in the cabinet: from clean to growl")),
                                 ui::knob (depthId, TRANS ("Strength of the pitch and level wobble: like moving the microphones closer")),
                                 ui::knob (balanceId, TRANS ("Left: more of the bass drum rotor. Right: more of the treble horn")),
                                 ui::knob (widthId, TRANS ("Angle between the two microphones")),
                                 ui::knob (mixId) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Pitch Shifter

PitchShifterProcessor::PitchShifterProcessor()
    : InternalPlugin (info(), createLayout())
    , semitones (parameter (semitonesId)), cents (parameter (centsId)), grainMs (parameter (grainId))
    , feedback (parameter (feedbackId)), mix (parameter (mixId))
{
}

InternalPlugin::Info PitchShifterProcessor::info()
{
    return { .name = "FK Pitch Shifter", .category = "Modulation", .uniqueId = 0x464b001f };
}

juce::AudioProcessorValueTreeState::ParameterLayout PitchShifterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (semitonesId, TRANS ("Semitones"), { -24.0f, 24.0f, 1.0f }, 0.0f, "st"));
    layout.add (floatParameter (centsId, TRANS ("Cents"), { -100.0f, 100.0f, 1.0f }, 0.0f, "ct"));
    layout.add (floatParameter (grainId, TRANS ("Grain"), { 20.0f, 120.0f, 1.0f }, 60.0f, "ms"));
    layout.add (percentParameter (feedbackId, TRANS ("Feedback"), 0.0f, 0.0f, 90.0f));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 100.0f));
    return layout;
}

void PitchShifterProcessor::prepareToPlay (double sampleRate, int) { shifter.prepare (sampleRate); }
void PitchShifterProcessor::releaseResources() { shifter.reset(); }

void PitchShifterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    shifter.setSemitones (semitones.load() + cents.load() * 0.01f);
    shifter.setGrainMs (grainMs.load());
    shifter.setFeedback (feedback.load() * 0.01f);
    shifter.setMix (mix.load() * 0.01f);
    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    shifter.process ({ buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count });
}

ui::PanelDescription PitchShifterProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makePitchScene (getParameterState(), "semitones", "cents"); },
                   .sceneHeight = 120 },
                 { .title = TRANS ("Pitch"),
                   .controls = { ui::knob (semitonesId, TRANS ("Interval in semitones: 12 = one octave, 7 = a fifth")),
                                 ui::knob (centsId, TRANS ("Fine tuning. A few cents against the original, mixed in, gives a doubling effect")),
                                 ui::knob (grainId, TRANS ("Length of the pieces: long = smoother, short = keeps attacks. Single notes come out cleanest")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (feedbackId, TRANS ("Feeds the shifted sound back in: each repeat climbs or falls another step")),
                                 ui::knob (mixId) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Test Generator

TestGeneratorProcessor::TestGeneratorProcessor()
    : InternalPlugin (info(), createLayout())
    , enabled (parameter (enabledId)), type (parameter (typeId)), frequencyHz (parameter (frequencyId))
    , levelDb (parameter (levelId)), sweepSeconds (parameter (sweepId))
{
}

InternalPlugin::Info TestGeneratorProcessor::info()
{
    return { .name = "FK Test Generator", .category = "Utility", .uniqueId = 0x464b0020 };
}

juce::AudioProcessorValueTreeState::ParameterLayout TestGeneratorProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (boolParameter (enabledId, TRANS ("On"), false));
    layout.add (choiceParameter (typeId, TRANS ("Type"), { TRANS ("Sine"), TRANS ("White Noise"), TRANS ("Pink Noise"), TRANS ("Sweep") }, 0));
    layout.add (floatParameter (frequencyId, TRANS ("Frequency"), frequencyRange(), 1000.0f, "Hz"));
    layout.add (floatParameter (levelId, TRANS ("Level"), { -80.0f, 0.0f, 0.1f }, -18.0f, "dB"));
    layout.add (floatParameter (sweepId, TRANS ("Sweep Time"), { 1.0f, 60.0f, 0.1f }, 10.0f, "s"));
    return layout;
}

void TestGeneratorProcessor::prepareToPlay (double sampleRate, int) { generator.prepare (sampleRate); }
void TestGeneratorProcessor::releaseResources() { generator.reset(); }

void TestGeneratorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    if (buffer.getNumChannels() < 2 || enabled.load() < 0.5f)
        return;

    generator.setType (static_cast<dsp::generators::SignalGenerator::Type> (std::clamp (static_cast<int> (type.load()), 0, 3)));
    generator.setFrequencyHz (frequencyHz.load());
    generator.setLevelDb (levelDb.load());
    generator.setSweepSeconds (sweepSeconds.load());
    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    generator.process ({ buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count });
}

ui::PanelDescription TestGeneratorProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeSignalScene (getParameterState(), "type", "frequency", "level", "on"); },
                   .sceneHeight = 130 },
                 { .title = TRANS ("Generator"),
                   .controls = { ui::knob (enabledId, TRANS ("Replaces the signal on this track with the test signal. Start with a low level")),
                                 ui::knob (typeId, TRANS ("Sine: one tone. White noise: all frequencies, bright. Pink noise: equal per octave, for speaker setup. Sweep: a tone rising from 20 Hz to 20 kHz")),
                                 ui::knob (frequencyId, TRANS ("Frequency of the sine")),
                                 ui::knob (levelId, TRANS ("Peak of the sine or average level of the noise")),
                                 ui::knob (sweepId, TRANS ("Duration of one sweep")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Channel Strip

ChannelStripProcessor::ChannelStripProcessor()
    : InternalPlugin (info(), createLayout())
{
    for (const char* id : stripIds)
        values.push_back (&parameter (id));
}

InternalPlugin::Info ChannelStripProcessor::info()
{
    return { .name = "FK Channel Strip", .category = "Dynamik", .uniqueId = 0x464b0021 };
}

float ChannelStripProcessor::value (std::size_t index) const noexcept
{
    return values[index]->load();
}

juce::AudioProcessorValueTreeState::ParameterLayout ChannelStripProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (boolParameter (stripIds[gateOn], TRANS ("Gate On"), false));
    layout.add (floatParameter (stripIds[gateThreshold], TRANS ("Gate Threshold"), { -80.0f, 0.0f, 0.1f }, -50.0f, "dB"));
    layout.add (floatParameter (stripIds[gateRelease], TRANS ("Gate Release"), { 10.0f, 1000.0f, 1.0f, 0.4f }, 120.0f, "ms"));
    layout.add (boolParameter (stripIds[compOn], TRANS ("Comp On"), true));
    layout.add (floatParameter (stripIds[compThreshold], TRANS ("Comp Threshold"), { -60.0f, 0.0f, 0.1f }, -18.0f, "dB"));
    layout.add (floatParameter (stripIds[compRatio], TRANS ("Comp Ratio"), { 1.0f, 20.0f, 0.1f, 0.4f }, 3.0f, ":1"));
    layout.add (floatParameter (stripIds[compAttack], TRANS ("Comp Attack"), { 0.1f, 200.0f, 0.1f, 0.3f }, 10.0f, "ms"));
    layout.add (floatParameter (stripIds[compRelease], TRANS ("Comp Release"), { 5.0f, 2000.0f, 1.0f, 0.3f }, 120.0f, "ms"));
    layout.add (floatParameter (stripIds[compMakeup], TRANS ("Comp Makeup"), { 0.0f, 24.0f, 0.1f }, 0.0f, "dB"));
    layout.add (boolParameter (stripIds[eqOn], TRANS ("EQ On"), true));
    layout.add (boolParameter (stripIds[eqHighPassOn], TRANS ("HP On"), false));
    layout.add (floatParameter (stripIds[eqHighPassFreq], TRANS ("HP Freq"), { 20.0f, 1000.0f, 1.0f, 0.4f }, 80.0f, "Hz"));
    layout.add (floatParameter (stripIds[eqLowFreq], TRANS ("Low Freq"), frequencyRange(), 100.0f, "Hz"));
    layout.add (floatParameter (stripIds[eqLowGain], TRANS ("Low Gain"), { -18.0f, 18.0f, 0.1f }, 0.0f, "dB"));
    layout.add (floatParameter (stripIds[eqLowMidFreq], TRANS ("Low Mid Freq"), frequencyRange(), 400.0f, "Hz"));
    layout.add (floatParameter (stripIds[eqLowMidGain], TRANS ("Low Mid Gain"), { -18.0f, 18.0f, 0.1f }, 0.0f, "dB"));
    layout.add (floatParameter (stripIds[eqHighMidFreq], TRANS ("High Mid Freq"), frequencyRange(), 2500.0f, "Hz"));
    layout.add (floatParameter (stripIds[eqHighMidGain], TRANS ("High Mid Gain"), { -18.0f, 18.0f, 0.1f }, 0.0f, "dB"));
    layout.add (floatParameter (stripIds[eqHighFreq], TRANS ("High Freq"), frequencyRange(), 8000.0f, "Hz"));
    layout.add (floatParameter (stripIds[eqHighGain], TRANS ("High Gain"), { -18.0f, 18.0f, 0.1f }, 0.0f, "dB"));
    layout.add (boolParameter (stripIds[satOn], TRANS ("Saturation On"), false));
    layout.add (floatParameter (stripIds[satDrive], TRANS ("Saturation Drive"), { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    layout.add (boolParameter (stripIds[limiterOn], TRANS ("Limiter On"), false));
    layout.add (floatParameter (stripIds[limiterCeiling], TRANS ("Limiter Ceiling"), { -12.0f, 0.0f, 0.1f }, -0.3f, "dB"));
    layout.add (floatParameter (stripIds[stripOutput], TRANS ("Output"), { -24.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    return layout;
}

void ChannelStripProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    spectrumAnalyser.prepare (sampleRate);
    gateLeft.prepare (sampleRate);
    gateRight.prepare (sampleRate);
    compressor.prepare (sampleRate);
    equaliser.prepare (sampleRate);

    for (auto& tube : tubes)
        tube.prepare (sampleRate);

    limiter.prepare (sampleRate, lookaheadMs);
    limiter.setReleaseMs (100.0);
    detector.assign (static_cast<std::size_t> (std::max (1, samplesPerBlock)), 0.0f);
    setLatencySamples (static_cast<int> (limiter.getLatencySamples()));
}

void ChannelStripProcessor::releaseResources()
{
    compressor.reset();
    equaliser.reset();
    limiter.reset();
}

void ChannelStripProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || detector.empty())
        return;

    const auto total = static_cast<std::size_t> (buffer.getNumSamples());
    float* const leftData = buffer.getWritePointer (0);
    float* const rightData = buffer.getWritePointer (1);

    // Einstellungen je Block. Ausgeschaltete Stufen werden neutral gestellt statt übersprungen,
    // wo sie Zustand halten, der beim Wiedereinschalten stimmen soll.
    for (auto* gate : { &gateLeft, &gateRight })
    {
        gate->setThresholdDb (value (gateThreshold));
        gate->setReleaseMs (value (gateRelease));
    }

    compressor.setThresholdDb (value (compThreshold));
    compressor.setRatio (value (compRatio));
    compressor.setAttackMs (value (compAttack));
    compressor.setReleaseMs (value (compRelease));
    compressor.setMakeupGainDb (value (compMakeup));

    using dsp::filters::ParametricEq;
    ParametricEq::Settings eq;
    const bool eqActive = value (eqOn) > 0.5f;
    eq.highPass = { .enabled = eqActive && value (eqHighPassOn) > 0.5f, .frequencyHz = value (eqHighPassFreq), .slopeDb = 12 };
    eq.bands[0] = { .enabled = eqActive, .type = ParametricEq::BandType::lowShelf, .frequencyHz = value (eqLowFreq), .gainDb = value (eqLowGain) };
    eq.bands[1] = { .enabled = eqActive, .frequencyHz = value (eqLowMidFreq), .gainDb = value (eqLowMidGain), .q = 1.0f };
    eq.bands[2] = { .enabled = eqActive, .frequencyHz = value (eqHighMidFreq), .gainDb = value (eqHighMidGain), .q = 1.0f };
    eq.bands[3] = { .enabled = eqActive, .type = ParametricEq::BandType::highShelf, .frequencyHz = value (eqHighFreq), .gainDb = value (eqHighGain) };
    equaliser.setSettings (eq);

    const float drive = value (satDrive);
    const float driveLinear = juce::Decibels::decibelsToGain (drive);

    for (auto& tube : tubes)
        tube.setDriveDb (drive);

    limiter.setCeilingDb (value (limiterOn) > 0.5f ? value (limiterCeiling) : 24.0f); // aus: weit über jedem Pegel, die Verzögerung bleibt
    const float output = juce::Decibels::decibelsToGain (value (stripOutput));

    for (std::size_t start = 0; start < total; start += detector.size())
    {
        const std::size_t count = std::min (detector.size(), total - start);
        const std::span<float> left (leftData + start, count);
        const std::span<float> right (rightData + start, count);

        if (value (gateOn) > 0.5f)
        {
            // Beide Seiten öffnen gemeinsam: gemessen wird der lautere Kanal.
            for (std::size_t i = 0; i < count; ++i)
                detector[i] = std::max (std::abs (left[i]), std::abs (right[i]));

            gateLeft.process (left, { detector.data(), count });
            gateRight.process (right, { detector.data(), count });
        }

        if (value (compOn) > 0.5f)
            compressor.process (left, right);

        equaliser.process (left, right);

        if (value (satOn) > 0.5f)
        {
            for (std::size_t i = 0; i < count; ++i)
            {
                left[i] = tubes[0].processSample (left[i]) / driveLinear;
                right[i] = tubes[1].processSample (right[i]) / driveLinear;
            }
        }

        limiter.process (left, right);

        for (std::size_t i = 0; i < count; ++i)
        {
            left[i] *= output;
            right[i] *= output;
        }
    }

    compressorReductionDb.store (value (compOn) > 0.5f ? compressor.getCurrentGainReductionDb() : 0.0f);
    limiterReductionDb.store (limiter.getCurrentGainReductionDb());

    spectrumAnalyser.push (buffer); // für die Grafik
}

float ChannelStripProcessor::getCompressorReductionDb() const noexcept { return compressorReductionDb.load(); }
float ChannelStripProcessor::getLimiterReductionDb() const noexcept { return limiterReductionDb.load(); }

ui::PanelDescription ChannelStripProcessor::describePanel()
{
    const auto named = [] (std::size_t index, const juce::String& label) { return ui::namedKnob (stripIds[index], label); };

    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this]
                   {
                       // Kurve des Equalizers im Kanalzug: Hochpass, zwei Kuhschwänze, zwei Glocken.
                       auto& state = getParameterState();
                       const auto read = [&state] (const char* id) { return state.getRawParameterValue (id); };
                       const auto* eqOn = read ("eqOn");
                       const auto* hpOn = read ("eqHpOn");
                       const auto* hpFreq = read ("eqHpFreq");
                       const auto* lowFreq = read ("eqLowFreq");
                       const auto* lowGain = read ("eqLowGain");
                       const auto* lowMidFreq = read ("eqLowMidFreq");
                       const auto* lowMidGain = read ("eqLowMidGain");
                       const auto* highMidFreq = read ("eqHighMidFreq");
                       const auto* highMidGain = read ("eqHighMidGain");
                       const auto* highFreq = read ("eqHighFreq");
                       const auto* highGain = read ("eqHighGain");
                       const std::vector<ui::SpectrumCurveView::Handle> handles {
                           { state.getParameter ("eqHpFreq"), nullptr, nullptr, ui::theme::textSecondary, "HP" },
                           { state.getParameter ("eqLowFreq"), state.getParameter ("eqLowGain"), nullptr, ui::theme::accent, "L" },
                           { state.getParameter ("eqLowMidFreq"), state.getParameter ("eqLowMidGain"), nullptr, ui::theme::meterLow, "LM" },
                           { state.getParameter ("eqHighMidFreq"), state.getParameter ("eqHighMidGain"), nullptr, ui::theme::meterMid, "HM" },
                           { state.getParameter ("eqHighFreq"), state.getParameter ("eqHighGain"), nullptr, ui::theme::meterHigh, "H" },
                       };
                       return std::make_unique<ui::SpectrumCurveView> (
                           spectrumAnalyser,
                           [=] (float hz)
                           {
                               if (eqOn->load() < 0.5f)
                                   return 0.0f;

                               float db = ui::lowShelfDb (hz, lowFreq->load(), lowGain->load()) + ui::bellDb (hz, lowMidFreq->load(), lowMidGain->load(), 1.0f) +
                                          ui::bellDb (hz, highMidFreq->load(), highMidGain->load(), 1.0f) + ui::highShelfDb (hz, highFreq->load(), highGain->load());

                               if (hpOn->load() > 0.5f)
                                   db += ui::highPassDb (hz, hpFreq->load());

                               return db;
                           },
                           handles);
                   },
                   .sceneHeight = 200 },
                 { .title = TRANS ("Gate"),
                   .controls = { named (gateOn, TRANS ("On")), named (gateThreshold, TRANS ("Threshold")), named (gateRelease, TRANS ("Release")) } },
                 { .title = TRANS ("Compressor"),
                   .controls = { named (compOn, TRANS ("On")), named (compThreshold, TRANS ("Threshold")), named (compRatio, TRANS ("Ratio")),
                                 named (compAttack, TRANS ("Attack")), named (compRelease, TRANS ("Release")), named (compMakeup, TRANS ("Makeup")),
                                 ui::gainReduction ([this] { return getCompressorReductionDb(); }) } },
                 { .title = TRANS ("EQ"),
                   .controls = { named (eqOn, TRANS ("On")), named (eqHighPassOn, TRANS ("HP On")), named (eqHighPassFreq, TRANS ("HP Freq")),
                                 named (eqLowFreq, TRANS ("Low Freq")), named (eqLowGain, TRANS ("Low Gain")),
                                 named (eqLowMidFreq, TRANS ("Low Mid Freq")), named (eqLowMidGain, TRANS ("Low Mid Gain")) } },
                 { .title = TRANS ("EQ High"),
                   .controls = { named (eqHighMidFreq, TRANS ("High Mid Freq")), named (eqHighMidGain, TRANS ("High Mid Gain")),
                                 named (eqHighFreq, TRANS ("High Freq")), named (eqHighGain, TRANS ("High Gain")) } },
                 { .title = TRANS ("Saturation"),
                   .controls = { named (satOn, TRANS ("On")), named (satDrive, TRANS ("Drive")) } },
                 { .title = TRANS ("Limiter"),
                   .controls = { named (limiterOn, TRANS ("On")), named (limiterCeiling, TRANS ("Ceiling")),
                                 ui::gainReduction ([this] { return getLimiterReductionDb(); }),
                                 named (stripOutput, TRANS ("Output")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Convolution Reverb

ConvolutionReverbProcessor::ConvolutionReverbProcessor()
    : InternalPlugin (info(), createLayout())
    , preDelayMs (parameter (preDelayId)), lowCutHz (parameter (lowCutId)), highCutHz (parameter (highCutId)), mix (parameter (mixId))
{
}

ConvolutionReverbProcessor::~ConvolutionReverbProcessor() = default;

InternalPlugin::Info ConvolutionReverbProcessor::info()
{
    return { .name = "FK Convolution Reverb", .category = "Raum", .uniqueId = 0x464b0022 };
}

juce::AudioProcessorValueTreeState::ParameterLayout ConvolutionReverbProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (preDelayId, TRANS ("Pre-Delay"), { 0.0f, 250.0f, 0.1f, 0.5f }, 0.0f, "ms"));
    layout.add (floatParameter (lowCutId, TRANS ("Low Cut"), { 20.0f, 1000.0f, 1.0f, 0.4f }, 80.0f, "Hz"));
    layout.add (floatParameter (highCutId, TRANS ("High Cut"), { 1000.0f, 20000.0f, 1.0f, 0.4f }, 20000.0f, "Hz"));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 25.0f));
    return layout;
}

void ConvolutionReverbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (std::max (1, samplesPerBlock)), 2 };
    convolution.prepare (spec);
    preDelay.setMaximumDelayInSamples (static_cast<int> (0.26 * sampleRate));
    preDelay.prepare (spec);
    lastLowCut = -1.0f;
    lastHighCut = -1.0f;

    for (auto* filter : { &lowCutLeft, &lowCutRight, &highCutLeft, &highCutRight })
        filter->reset();

    wet.setSize (2, std::max (1, samplesPerBlock));
}

void ConvolutionReverbProcessor::releaseResources()
{
    convolution.reset();
    preDelay.reset();
}

double ConvolutionReverbProcessor::getTailLengthSeconds() const
{
    return impulseSeconds.load() + static_cast<double> (preDelayMs.load()) * 0.001;
}

bool ConvolutionReverbProcessor::loadImpulseResponse (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
        return false;

    impulseSeconds.store (static_cast<double> (reader->lengthInSamples) / reader->sampleRate);
    convolution.loadImpulseResponse (file,
                                     juce::dsp::Convolution::Stereo::yes,
                                     juce::dsp::Convolution::Trim::yes,
                                     0,
                                     juce::dsp::Convolution::Normalise::yes);
    parameters.state.setProperty (impulseFileProperty, file.getFullPathName(), nullptr);
    hasImpulse.store (true);
    return true;
}

juce::File ConvolutionReverbProcessor::getImpulseResponseFile() const
{
    const auto path = parameters.state.getProperty (impulseFileProperty).toString();
    return path.isNotEmpty() ? juce::File (path) : juce::File();
}

void ConvolutionReverbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    InternalPlugin::setStateInformation (data, sizeInBytes);

    // Die Datei steht als Eigenschaft im Zustand; nach dem Laden des Projekts wieder öffnen.
    if (const auto file = getImpulseResponseFile(); file != juce::File())
        if (! loadImpulseResponse (file))
            juce::Logger::writeToLog ("FK Convolution Reverb: " + file.getFullPathName());
}

void ConvolutionReverbProcessor::chooseFile()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        TRANS ("Choose impulse response"), getImpulseResponseFile().getParentDirectory(), "*.wav;*.aif;*.aiff;*.flac");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  if (const auto file = chooser.getResult(); file != juce::File())
                                      loadImpulseResponse (file);
                              });
}

juce::String ConvolutionReverbProcessor::getStatusText() const
{
    if (! hasImpulse.load())
        return TRANS ("No impulse response loaded");

    return getImpulseResponseFile().getFileNameWithoutExtension() + "  " + juce::String (impulseSeconds.load(), 1) + " s";
}

void ConvolutionReverbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || ! hasImpulse.load() || currentSampleRate <= 0.0)
        return;

    const float lowCut = lowCutHz.load();
    const float highCut = juce::jmin (highCutHz.load(), static_cast<float> (currentSampleRate * 0.45));

    if (lowCut != lastLowCut)
    {
        lastLowCut = lowCut;
        const auto coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (currentSampleRate, lowCut);
        *lowCutLeft.coefficients = coefficients;
        *lowCutRight.coefficients = coefficients;
    }

    if (highCut != lastHighCut)
    {
        lastHighCut = highCut;
        const auto coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (currentSampleRate, highCut);
        *highCutLeft.coefficients = coefficients;
        *highCutRight.coefficients = coefficients;
    }

    preDelay.setDelay (static_cast<float> (static_cast<double> (preDelayMs.load()) * 0.001 * currentSampleRate));
    const float wetGain = mix.load() * 0.01f;
    const float dryGain = 1.0f - wetGain;
    const int total = buffer.getNumSamples();

    for (int start = 0; start < total; start += wet.getNumSamples())
    {
        const int count = juce::jmin (wet.getNumSamples(), total - start);

        // Hallweg: Vorverzögerung, Faltung, Low Cut und High Cut; danach zum Original mischen.
        for (int channel = 0; channel < 2; ++channel)
        {
            const float* source = buffer.getReadPointer (channel, start);
            float* target = wet.getWritePointer (channel);

            for (int i = 0; i < count; ++i)
            {
                preDelay.pushSample (channel, source[i]);
                target[i] = preDelay.popSample (channel);
            }
        }

        juce::dsp::AudioBlock<float> block (wet.getArrayOfWritePointers(), 2, static_cast<std::size_t> (count));
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));

        for (int i = 0; i < count; ++i)
        {
            const float left = highCutLeft.processSample (lowCutLeft.processSample (wet.getSample (0, i)));
            const float right = highCutRight.processSample (lowCutRight.processSample (wet.getSample (1, i)));
            buffer.setSample (0, start + i, dryGain * buffer.getSample (0, start + i) + wetGain * left);
            buffer.setSample (1, start + i, dryGain * buffer.getSample (1, start + i) + wetGain * right);
        }
    }
}

ui::PanelDescription ConvolutionReverbProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Impulse response"),
                   .controls = { ui::action (TRANS ("Load..."), [this] { chooseFile(); }),
                                 ui::status ([this] { return getStatusText(); }) } },
                 { .title = TRANS ("Reverb"),
                   .controls = { ui::knob (preDelayId, TRANS ("Gap before the first reflections: separates the voice from the room")),
                                 ui::knob (lowCutId, TRANS ("Keeps bass out of the reverb so it does not boom")),
                                 ui::knob (highCutId, TRANS ("Removes highs from the reverb: darker, further away")),
                                 ui::knob (mixId, TRANS ("Amount of reverb. On an FX track (send) use 100 %")) } } } };
}

// clang-format on

} // namespace fk::plugins
