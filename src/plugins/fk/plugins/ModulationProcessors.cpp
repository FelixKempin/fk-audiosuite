#include "fk/plugins/ModulationProcessors.h"

#include "fk/plugins/DelayProcessor.h"
#include "fk/plugins/ParameterHelpers.h"
#include "fk/plugins/ui/Scenes.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto rateId = "rate";
constexpr auto depthId = "depth";
constexpr auto delayId = "delay";
constexpr auto feedbackId = "feedback";
constexpr auto widthId = "width";
constexpr auto mixId = "mix";
constexpr auto stagesId = "stages";
constexpr auto centreId = "centre";
constexpr auto syncId = "sync";
constexpr auto noteId = "note";
constexpr auto shapeId = "shape";
constexpr auto panId = "pan";
constexpr auto typeId = "type";
constexpr auto cutoffId = "cutoff";
constexpr auto resonanceId = "resonance";
constexpr auto lfoDepthId = "lfodepth";
constexpr auto envelopeId = "envelope";
constexpr auto bitsId = "bits";

juce::NormalisableRange<float> rateRange()
{
    return { 0.05f, 10.0f, 0.01f, 0.4f };
}

/// Die beiden Kanäle des Blocks als Spannen; leer, wenn der Block kein Stereo trägt.
struct StereoSpans
{
    std::span<float> left;
    std::span<float> right;
};

StereoSpans stereoOf (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return {};

    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    return { { buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count } };
}

/// Tempo der Schwingung: frei in Hz oder ein Durchlauf je Notenwert zum Host-Tempo.
float syncedRateHz (juce::AudioProcessor& processor, bool sync, int noteIndex, float freeRateHz)
{
    if (! sync)
        return freeRateHz;

    return static_cast<float> (hostBpm (processor) / 60.0 / DelayProcessor::noteLengthInQuarters (noteIndex));
}
} // namespace

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off

// ---------------------------------------------------------------------------------------------
// FK Chorus

ChorusProcessor::ChorusProcessor()
    : InternalPlugin (info(), createLayout())
    , rateHz (parameter (rateId)), depth (parameter (depthId)), delayMs (parameter (delayId))
    , width (parameter (widthId)), mix (parameter (mixId))
{
}

InternalPlugin::Info ChorusProcessor::info()
{
    return { .name = "FK Chorus", .category = "Modulation", .uniqueId = 0x464b0011 };
}

juce::AudioProcessorValueTreeState::ParameterLayout ChorusProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (rateId, TRANS ("Rate"), rateRange(), 0.8f, "Hz"));
    layout.add (percentParameter (depthId, TRANS ("Depth"), 40.0f));
    layout.add (floatParameter (delayId, TRANS ("Delay"), { 5.0f, 30.0f, 0.1f }, 12.0f, "ms"));
    layout.add (percentParameter (widthId, TRANS ("Width"), 100.0f));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 50.0f));
    return layout;
}

void ChorusProcessor::prepareToPlay (double sampleRate, int) { chorus.prepare (sampleRate); }
void ChorusProcessor::releaseResources() { chorus.reset(); }

void ChorusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto stereo = stereoOf (buffer);

    if (stereo.left.empty())
        return;

    chorus.setSettings ({ .delayMs = delayMs.load(),
                          .depth = depth.load() * 0.01f,
                          .rateHz = rateHz.load(),
                          .stereoPhase = width.load() * 0.0025f,
                          .mix = mix.load() * 0.01f,
                          .voices = 3 });
    chorus.process (stereo.left, stereo.right);
}

ui::PanelDescription ChorusProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeLfoScene (getParameterState(), { .readRateHz = [this] { return rateHz.load(); }, .rateId = "rate", .depthId = "depth", .shapeId = {}, .widthId = "width", .label = TRANS ("Delay time") }); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Chorus"),
                   .controls = { ui::knob (rateId, TRANS ("Speed of the wavering")),
                                 ui::knob (depthId, TRANS ("How far the copies drift in pitch: low = subtle thickening, high = seasick")),
                                 ui::knob (delayId, TRANS ("Distance of the copies from the original: short = tight, long = roomy")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (widthId, TRANS ("Left and right waver out of step: wider")),
                                 ui::knob (mixId, TRANS ("50 % gives the strongest effect")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Flanger

FlangerProcessor::FlangerProcessor()
    : InternalPlugin (info(), createLayout())
    , rateHz (parameter (rateId)), depth (parameter (depthId)), delayMs (parameter (delayId))
    , feedback (parameter (feedbackId)), width (parameter (widthId)), mix (parameter (mixId))
{
}

InternalPlugin::Info FlangerProcessor::info()
{
    return { .name = "FK Flanger", .category = "Modulation", .uniqueId = 0x464b0012 };
}

juce::AudioProcessorValueTreeState::ParameterLayout FlangerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (rateId, TRANS ("Rate"), rateRange(), 0.3f, "Hz"));
    layout.add (percentParameter (depthId, TRANS ("Depth"), 70.0f));
    layout.add (floatParameter (delayId, TRANS ("Delay"), { 0.3f, 10.0f, 0.01f, 0.5f }, 2.5f, "ms"));
    layout.add (percentParameter (feedbackId, TRANS ("Feedback"), 50.0f, -95.0f, 95.0f));
    layout.add (percentParameter (widthId, TRANS ("Width"), 50.0f));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 50.0f));
    return layout;
}

void FlangerProcessor::prepareToPlay (double sampleRate, int) { flanger.prepare (sampleRate); }
void FlangerProcessor::releaseResources() { flanger.reset(); }

void FlangerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto stereo = stereoOf (buffer);

    if (stereo.left.empty())
        return;

    flanger.setSettings ({ .delayMs = delayMs.load(),
                           .depth = depth.load() * 0.01f,
                           .rateHz = rateHz.load(),
                           .feedback = feedback.load() * 0.01f,
                           .stereoPhase = width.load() * 0.005f,
                           .mix = mix.load() * 0.01f,
                           .voices = 1 });
    flanger.process (stereo.left, stereo.right);
}

ui::PanelDescription FlangerProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeLfoScene (getParameterState(), { .readRateHz = [this] { return rateHz.load(); }, .rateId = "rate", .depthId = "depth", .shapeId = {}, .widthId = "width", .label = TRANS ("Delay time") }); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Flanger"),
                   .controls = { ui::knob (rateId, TRANS ("Speed of the sweep")),
                                 ui::knob (depthId, TRANS ("How far the notches travel through the spectrum")),
                                 ui::knob (delayId, TRANS ("Position of the notches: short = bright and metallic, long = deep")),
                                 ui::knob (feedbackId, TRANS ("Sharpens the notches into a jet sound. Negative values sound hollow")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (widthId, TRANS ("Left and right sweep out of step: wider")),
                                 ui::knob (mixId, TRANS ("50 % gives the strongest effect")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Phaser

PhaserProcessor::PhaserProcessor()
    : InternalPlugin (info(), createLayout())
    , stages (parameter (stagesId)), rateHz (parameter (rateId)), depth (parameter (depthId))
    , centreHz (parameter (centreId)), feedback (parameter (feedbackId)), width (parameter (widthId)), mix (parameter (mixId))
{
}

InternalPlugin::Info PhaserProcessor::info()
{
    return { .name = "FK Phaser", .category = "Modulation", .uniqueId = 0x464b0013 };
}

juce::AudioProcessorValueTreeState::ParameterLayout PhaserProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (choiceParameter (stagesId, TRANS ("Stages"), { "4", "6", "8", "12" }, 1));
    layout.add (floatParameter (rateId, TRANS ("Rate"), rateRange(), 0.4f, "Hz"));
    layout.add (percentParameter (depthId, TRANS ("Depth"), 70.0f));
    layout.add (floatParameter (centreId, TRANS ("Centre"), { 100.0f, 5000.0f, 1.0f, 0.4f }, 800.0f, "Hz"));
    layout.add (percentParameter (feedbackId, TRANS ("Feedback"), 30.0f, 0.0f, 95.0f));
    layout.add (percentParameter (widthId, TRANS ("Width"), 50.0f));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 50.0f));
    return layout;
}

void PhaserProcessor::prepareToPlay (double sampleRate, int) { phaser.prepare (sampleRate); }
void PhaserProcessor::releaseResources() { phaser.reset(); }

void PhaserProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto stereo = stereoOf (buffer);

    if (stereo.left.empty())
        return;

    constexpr std::array<int, 4> stageCounts { 4, 6, 8, 12 };
    phaser.setSettings ({ .stages = stageCounts[std::min (static_cast<std::size_t> (stages.load()), stageCounts.size() - 1)],
                          .centreHz = centreHz.load(),
                          .depth = depth.load() * 0.01f,
                          .rateHz = rateHz.load(),
                          .feedback = feedback.load() * 0.01f,
                          .stereoPhase = width.load() * 0.005f,
                          .mix = mix.load() * 0.01f });
    phaser.process (stereo.left, stereo.right);
}

ui::PanelDescription PhaserProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeLfoScene (getParameterState(), { .readRateHz = [this] { return rateHz.load(); }, .rateId = "rate", .depthId = "depth", .shapeId = {}, .widthId = "width", .label = TRANS ("Notch frequency") }); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Phaser"),
                   .controls = { ui::knob (stagesId, TRANS ("Every two stages make one notch: more stages = denser, more pronounced")),
                                 ui::knob (rateId, TRANS ("Speed of the sweep")),
                                 ui::knob (depthId, TRANS ("How far the notches travel, up to two octaves up and down")),
                                 ui::knob (centreId, TRANS ("Frequency the notches move around")),
                                 ui::knob (feedbackId, TRANS ("Sharpens the notches: from soft swirl to resonant whistle")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (widthId, TRANS ("Left and right sweep out of step: wider")),
                                 ui::knob (mixId, TRANS ("50 % gives the strongest effect")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Tremolo

TremoloProcessor::TremoloProcessor()
    : InternalPlugin (info(), createLayout())
    , sync (parameter (syncId)), note (parameter (noteId)), rateHz (parameter (rateId))
    , depth (parameter (depthId)), shape (parameter (shapeId)), pan (parameter (panId))
{
}

InternalPlugin::Info TremoloProcessor::info()
{
    return { .name = "FK Tremolo", .category = "Modulation", .uniqueId = 0x464b0014 };
}

juce::AudioProcessorValueTreeState::ParameterLayout TremoloProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (boolParameter (syncId, TRANS ("Sync"), false));
    layout.add (choiceParameter (noteId, TRANS ("Note"), DelayProcessor::noteNames(), 5));
    layout.add (floatParameter (rateId, TRANS ("Rate"), { 0.1f, 20.0f, 0.01f, 0.4f }, 5.0f, "Hz"));
    layout.add (percentParameter (depthId, TRANS ("Depth"), 60.0f));
    layout.add (choiceParameter (shapeId, TRANS ("Shape"), { TRANS ("Sine"), TRANS ("Triangle"), TRANS ("Square") }, 0));
    layout.add (percentParameter (panId, TRANS ("Auto Pan"), 0.0f));
    return layout;
}

void TremoloProcessor::prepareToPlay (double sampleRate, int) { tremolo.prepare (sampleRate); }
void TremoloProcessor::releaseResources() { tremolo.reset(); }

void TremoloProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const float currentRate = syncedRateHz (*this, sync.load() > 0.5f, static_cast<int> (note.load()), rateHz.load());
    shownRateHz.store (currentRate); // für die Grafik, auch bei Tempo-Sync
    const auto stereo = stereoOf (buffer);

    if (stereo.left.empty())
        return;

    tremolo.setSettings ({ .shape = static_cast<dsp::modulation::Lfo::Shape> (std::clamp (static_cast<int> (shape.load()), 0, 2)),
                           .rateHz = currentRate,
                           .depth = depth.load() * 0.01f,
                           .stereoPhase = pan.load() * 0.005f });
    tremolo.process (stereo.left, stereo.right);
}

ui::PanelDescription TremoloProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeLfoScene (getParameterState(), { .readRateHz = [this] { const float shown = shownRateHz.load(); return shown > 0.0f ? shown : rateHz.load(); }, .rateId = "rate", .depthId = "depth", .shapeId = "shape", .widthId = "pan", .label = TRANS ("Volume") }); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Time"),
                   .controls = { ui::knob (syncId, TRANS ("Time in the project's tempo (note value) instead of Hertz")),
                                 ui::knob (noteId, TRANS ("One swell per note value when synced: . = dotted, T = triplet")),
                                 ui::knob (rateId, TRANS ("Swells per second when Sync is off")) } },
                 { .title = TRANS ("Tremolo"),
                   .controls = { ui::knob (depthId, TRANS ("How far the level drops: 100 % = down to silence")),
                                 ui::knob (shapeId, TRANS ("Sine: soft. Triangle: even. Square: chopped")),
                                 ui::knob (panId, TRANS ("0 %: both sides swell together (tremolo). 100 %: the sound travels between left and right")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Auto Filter

AutoFilterProcessor::AutoFilterProcessor()
    : InternalPlugin (info(), createLayout())
    , type (parameter (typeId)), cutoffHz (parameter (cutoffId)), resonance (parameter (resonanceId))
    , sync (parameter (syncId)), note (parameter (noteId)), rateHz (parameter (rateId))
    , lfoDepth (parameter (lfoDepthId)), envelopeDepth (parameter (envelopeId)), width (parameter (widthId)), mix (parameter (mixId))
{
}

InternalPlugin::Info AutoFilterProcessor::info()
{
    return { .name = "FK Auto Filter", .category = "Filter", .uniqueId = 0x464b0015 };
}

juce::AudioProcessorValueTreeState::ParameterLayout AutoFilterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (choiceParameter (typeId, TRANS ("Type"), { TRANS ("Low-pass"), TRANS ("Band-pass"), TRANS ("High-pass") }, 0));
    layout.add (floatParameter (cutoffId, TRANS ("Cutoff"), { 20.0f, 20000.0f, 1.0f, 0.3f }, 1000.0f, "Hz"));
    layout.add (percentParameter (resonanceId, TRANS ("Resonance"), 40.0f));
    layout.add (boolParameter (syncId, TRANS ("Sync"), false));
    layout.add (choiceParameter (noteId, TRANS ("Note"), DelayProcessor::noteNames(), 8));
    layout.add (floatParameter (rateId, TRANS ("Rate"), rateRange(), 1.0f, "Hz"));
    layout.add (floatParameter (lfoDepthId, TRANS ("LFO Depth"), { 0.0f, 4.0f, 0.01f }, 0.0f, "oct"));
    layout.add (floatParameter (envelopeId, TRANS ("Envelope"), { -4.0f, 4.0f, 0.01f }, 0.0f, "oct"));
    layout.add (percentParameter (widthId, TRANS ("Width"), 0.0f));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 100.0f));
    return layout;
}

void AutoFilterProcessor::prepareToPlay (double sampleRate, int) { filter.prepare (sampleRate); }
void AutoFilterProcessor::releaseResources() { filter.reset(); }

void AutoFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto stereo = stereoOf (buffer);

    if (stereo.left.empty())
        return;

    filter.setSettings ({ .mode = static_cast<dsp::filters::StateVariableFilter::Mode> (std::clamp (static_cast<int> (type.load()), 0, 2)),
                          .cutoffHz = cutoffHz.load(),
                          .resonance = resonance.load() * 0.01f,
                          .lfoRateHz = syncedRateHz (*this, sync.load() > 0.5f, static_cast<int> (note.load()), rateHz.load()),
                          .lfoOctaves = lfoDepth.load(),
                          .envelopeOctaves = envelopeDepth.load(),
                          .stereoPhase = width.load() * 0.005f,
                          .mix = mix.load() * 0.01f });
    filter.process (stereo.left, stereo.right);
}

ui::PanelDescription AutoFilterProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeFilterScene (getParameterState(), { .typeId = "type", .cutoffId = "cutoff", .resonanceId = "resonance", .sweepId = "lfodepth" }); },
                   .sceneHeight = 170 },
                 { .title = TRANS ("Filter"),
                   .controls = { ui::knob (typeId, TRANS ("Low-pass removes highs, high-pass removes lows, band-pass keeps a region (wah)")),
                                 ui::knob (cutoffId, TRANS ("Frequency at rest; LFO and envelope move it from here")),
                                 ui::knob (resonanceId, TRANS ("Emphasis at the cutoff frequency: from smooth to whistling")) } },
                 { .title = TRANS ("LFO"),
                   .controls = { ui::knob (syncId, TRANS ("Time in the project's tempo (note value) instead of Hertz")),
                                 ui::knob (noteId, TRANS ("One sweep per note value when synced: . = dotted, T = triplet")),
                                 ui::knob (rateId, TRANS ("Sweeps per second when Sync is off")),
                                 ui::knob (lfoDepthId, TRANS ("How far the cutoff sweeps up and down, in octaves")) } },
                 { .title = TRANS ("Envelope"),
                   .controls = { ui::knob (envelopeId, TRANS ("The level of the signal moves the cutoff: positive opens on loud notes (auto-wah), negative closes")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (widthId, TRANS ("Left and right sweep out of step: wider")),
                                 ui::knob (mixId) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Bitcrusher

BitcrusherProcessor::BitcrusherProcessor()
    : InternalPlugin (info(), createLayout())
    , bits (parameter (bitsId)), rateHz (parameter (rateId)), mix (parameter (mixId))
{
}

InternalPlugin::Info BitcrusherProcessor::info()
{
    return { .name = "FK Bitcrusher", .category = "Verzerrung", .uniqueId = 0x464b0016 };
}

juce::AudioProcessorValueTreeState::ParameterLayout BitcrusherProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (bitsId, TRANS ("Bits"), { 1.0f, 24.0f, 0.1f, 0.6f }, 8.0f, "bit"));
    layout.add (floatParameter (rateId, TRANS ("Sample Rate"), { 200.0f, 48000.0f, 1.0f, 0.3f }, 48000.0f, "Hz"));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 100.0f));
    return layout;
}

void BitcrusherProcessor::prepareToPlay (double sampleRate, int) { crusher.prepare (sampleRate); }
void BitcrusherProcessor::releaseResources() { crusher.reset(); }

void BitcrusherProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto stereo = stereoOf (buffer);

    if (stereo.left.empty())
        return;

    crusher.setBits (bits.load());
    crusher.setRateHz (rateHz.load());
    crusher.setMix (mix.load() * 0.01f);
    crusher.process (stereo.left, stereo.right);
}

ui::PanelDescription BitcrusherProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeCrushScene (getParameterState(), "bits", "rate"); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Bitcrusher"),
                   .controls = { ui::knob (bitsId, TRANS ("Fewer bits: the signal snaps to coarse steps, gritty noise that follows the sound")),
                                 ui::knob (rateId, TRANS ("Lower sample rate: metallic mirror tones, like old samplers")),
                                 ui::knob (mixId) } } } };
}

// clang-format on

} // namespace fk::plugins
