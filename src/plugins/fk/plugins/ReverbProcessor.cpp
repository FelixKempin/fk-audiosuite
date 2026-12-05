#include "fk/plugins/ReverbProcessor.h"
#include "fk/plugins/ui/Scenes.h"

#include <algorithm>
#include <array>
#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto preDelayId = "predelay";
constexpr auto decayId = "decay";
constexpr auto sizeId = "size";
constexpr auto dampingId = "damping";
constexpr auto lowCutId = "lowcut";
constexpr auto diffusionId = "diffusion";
constexpr auto modulationId = "modulation";
constexpr auto widthId = "width";
constexpr auto mixId = "mix";
constexpr auto profileId = "profile";
constexpr auto earlyId = "early";
constexpr auto bassDecayId = "bassdecay";
constexpr auto highCutId = "highcut";
constexpr auto duckingId = "ducking";
constexpr auto freezeId = "freeze";

constexpr int classicProfile = 0; ///< der frühere Hall; die Profile von RoomReverb folgen ab 1
constexpr int defaultProfile = 3; ///< Hall

/// Ein Werks-Programm: Profil und die Regler, die den Raum ausmachen. Mix bleibt, wie er ist
/// (Insert oder Send entscheidet der Nutzer).
struct Program
{
    const char* name;
    int profile;
    float preDelayMs;
    float decaySeconds;
    float sizePercent;
    float dampingHz;
    float bassDecayPercent;
    float earlyPercent;
    float diffusionPercent;
    float modulationPercent;
};

constexpr std::array<Program, 13> programs { {
    { NEEDS_TRANS ("Default"), 3, 20.0f, 2.0f, 100.0f, 8000.0f, 100.0f, 50.0f, 70.0f, 30.0f },
    { NEEDS_TRANS ("Drum Room"), 1, 5.0f, 0.6f, 90.0f, 9000.0f, 90.0f, 60.0f, 60.0f, 15.0f },
    { NEEDS_TRANS ("Tight Booth"), 6, 0.0f, 0.3f, 70.0f, 7000.0f, 80.0f, 70.0f, 55.0f, 10.0f },
    { NEEDS_TRANS ("Studio Ambience"), 6, 8.0f, 0.5f, 110.0f, 10000.0f, 100.0f, 60.0f, 70.0f, 20.0f },
    { NEEDS_TRANS ("Vocal Chamber"), 2, 30.0f, 1.4f, 100.0f, 7500.0f, 90.0f, 45.0f, 80.0f, 30.0f },
    { NEEDS_TRANS ("Warm Chamber"), 2, 15.0f, 1.9f, 115.0f, 5000.0f, 120.0f, 40.0f, 85.0f, 35.0f },
    { NEEDS_TRANS ("Vocal Plate"), 5, 40.0f, 1.8f, 100.0f, 9500.0f, 80.0f, 0.0f, 90.0f, 40.0f },
    { NEEDS_TRANS ("Snare Plate"), 5, 10.0f, 1.1f, 85.0f, 11000.0f, 70.0f, 0.0f, 85.0f, 30.0f },
    { NEEDS_TRANS ("Concert Hall"), 3, 25.0f, 2.4f, 110.0f, 7000.0f, 115.0f, 45.0f, 80.0f, 35.0f },
    { NEEDS_TRANS ("Large Hall"), 3, 35.0f, 3.5f, 135.0f, 6000.0f, 125.0f, 40.0f, 85.0f, 40.0f },
    { NEEDS_TRANS ("Church"), 4, 45.0f, 4.5f, 110.0f, 5000.0f, 130.0f, 45.0f, 85.0f, 40.0f },
    { NEEDS_TRANS ("Cathedral"), 4, 60.0f, 8.0f, 140.0f, 4000.0f, 150.0f, 35.0f, 90.0f, 50.0f },
    { NEEDS_TRANS ("Endless Pad"), 3, 0.0f, 20.0f, 150.0f, 6000.0f, 100.0f, 0.0f, 100.0f, 80.0f },
} };
} // namespace

ReverbProcessor::ReverbProcessor()
    : InternalPlugin (info(), createLayout())
    , preDelayMs (parameter (preDelayId))
    , decaySeconds (parameter (decayId))
    , sizePercent (parameter (sizeId))
    , dampingHz (parameter (dampingId))
    , lowCutHz (parameter (lowCutId))
    , diffusionPercent (parameter (diffusionId))
    , modulationPercent (parameter (modulationId))
    , widthPercent (parameter (widthId))
    , mixPercent (parameter (mixId))
    , profileChoice (parameter (profileId))
    , earlyPercent (parameter (earlyId))
    , bassDecayPercent (parameter (bassDecayId))
    , highCutHz (parameter (highCutId))
    , duckingPercent (parameter (duckingId))
    , freeze (parameter (freezeId))
{
}

InternalPlugin::Info ReverbProcessor::info()
{
    return { "FK Reverb", "Raum", 0x464b0006 };
}

juce::AudioProcessorValueTreeState::ParameterLayout ReverbProcessor::createLayout()
{
    using Attributes = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto add =
        [&layout] (
            const char* id, const char* name, juce::NormalisableRange<float> range, float value, const char* unit)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, juce::translate (name), range, value, Attributes().withLabel (unit)));
    };

    add (preDelayId, NEEDS_TRANS ("Pre-Delay"), { 0.0f, 250.0f, 0.1f, 0.5f }, 20.0f, "ms");
    add (decayId, NEEDS_TRANS ("Decay"), { 0.2f, 20.0f, 0.01f, 0.35f }, 2.0f, "s");
    add (sizeId, NEEDS_TRANS ("Size"), { 50.0f, 150.0f, 1.0f }, 100.0f, "%");
    add (dampingId, NEEDS_TRANS ("Damping"), { 1000.0f, 20000.0f, 1.0f, 0.4f }, 8000.0f, "Hz");
    add (lowCutId, NEEDS_TRANS ("Low Cut"), { 20.0f, 1000.0f, 1.0f, 0.4f }, 80.0f, "Hz");
    add (diffusionId, NEEDS_TRANS ("Diffusion"), { 0.0f, 100.0f, 1.0f }, 70.0f, "%");
    add (modulationId, NEEDS_TRANS ("Modulation"), { 0.0f, 100.0f, 1.0f }, 30.0f, "%");
    add (widthId, NEEDS_TRANS ("Width"), { 0.0f, 100.0f, 1.0f }, 100.0f, "%");
    add (mixId, NEEDS_TRANS ("Mix"), { 0.0f, 100.0f, 1.0f }, 25.0f, "%");

    // Später hinzugekommen (hinten angefügt): Raumprofil und was die Profile dazu brauchen.
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { profileId, 1 },
                                                              TRANS ("Room Type"),
                                                              juce::StringArray { TRANS ("Classic"),
                                                                                  TRANS ("Room"),
                                                                                  TRANS ("Chamber"),
                                                                                  TRANS ("Hall"),
                                                                                  TRANS ("Cathedral"),
                                                                                  TRANS ("Plate"),
                                                                                  TRANS ("Ambience") },
                                                              defaultProfile));
    add (earlyId, NEEDS_TRANS ("Early / Late"), { 0.0f, 100.0f, 1.0f }, 50.0f, "%");
    add (bassDecayId, NEEDS_TRANS ("Bass Decay"), { 50.0f, 200.0f, 1.0f }, 100.0f, "%");
    add (highCutId, NEEDS_TRANS ("High Cut"), { 1000.0f, 20000.0f, 1.0f, 0.4f }, 20000.0f, "Hz");
    add (duckingId, NEEDS_TRANS ("Ducking"), { 0.0f, 100.0f, 1.0f }, 0.0f, "%");
    layout.add (
        std::make_unique<juce::AudioParameterBool> (juce::ParameterID { freezeId, 1 }, TRANS ("Freeze"), false));
    return layout;
}

void ReverbProcessor::stateRestored (const juce::StringArray& savedParameterIds)
{
    // Projekt von vor den Raumprofilen: Es wurde mit dem früheren Hall gemischt.
    if (! savedParameterIds.contains (profileId))
        if (auto* parameter = parameters.getParameter (profileId))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (static_cast<float> (classicProfile)));
}

void ReverbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    classicReverb.prepare (sampleRate);
    roomReverb.prepare (sampleRate);
    wetLeft.assign (static_cast<std::size_t> (std::max (samplesPerBlock, 1)), 0.0f);
    wetRight.assign (wetLeft.size(), 0.0f);
}

void ReverbProcessor::releaseResources()
{
    classicReverb.reset();
    roomReverb.reset();
}

double ReverbProcessor::getTailLengthSeconds() const
{
    return static_cast<double> (decaySeconds.load()) + static_cast<double> (preDelayMs.load()) * 0.001;
}

int ReverbProcessor::getNumPrograms()
{
    return static_cast<int> (programs.size());
}

int ReverbProcessor::getCurrentProgram()
{
    return currentProgram;
}

const juce::String ReverbProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms())
               ? juce::translate (programs[static_cast<std::size_t> (index)].name)
               : juce::String();
}

void ReverbProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;

    currentProgram = index;
    const Program& program = programs[static_cast<std::size_t> (index)];
    const auto set = [this] (const char* id, float value)
    {
        if (auto* target = parameters.getParameter (id))
            target->setValueNotifyingHost (target->convertTo0to1 (value));
    };

    set (profileId, static_cast<float> (program.profile));
    set (preDelayId, program.preDelayMs);
    set (decayId, program.decaySeconds);
    set (sizeId, program.sizePercent);
    set (dampingId, program.dampingHz);
    set (bassDecayId, program.bassDecayPercent);
    set (earlyId, program.earlyPercent);
    set (diffusionId, program.diffusionPercent);
    set (modulationId, program.modulationPercent);
    set (freezeId, 0.0f);
}

void ReverbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || wetLeft.empty())
        return;

    const int profile = static_cast<int> (profileChoice.load());
    const bool classic = profile == classicProfile;

    // Beim Wechsel zwischen altem und neuem Hall beginnt der neue ohne alten Nachhall.
    if (classic != lastWasClassic)
    {
        classicReverb.reset();
        roomReverb.reset();
        lastWasClassic = classic;
    }

    if (classic)
        classicReverb.setSettings ({ .preDelayMs = preDelayMs.load(),
                                     .decaySeconds = decaySeconds.load(),
                                     .size = sizePercent.load() * 0.01f,
                                     .dampingHz = dampingHz.load(),
                                     .lowCutHz = lowCutHz.load(),
                                     .diffusion = diffusionPercent.load() * 0.01f,
                                     .modulation = modulationPercent.load() * 0.01f,
                                     .width = widthPercent.load() * 0.01f });
    else
        roomReverb.setSettings ({ .profile = static_cast<dsp::reverb::RoomReverb::Profile> (profile - 1),
                                  .preDelayMs = preDelayMs.load(),
                                  .decaySeconds = decaySeconds.load(),
                                  .size = sizePercent.load() * 0.01f,
                                  .dampingHz = dampingHz.load(),
                                  .bassDecay = bassDecayPercent.load() * 0.01f,
                                  .lowCutHz = lowCutHz.load(),
                                  .highCutHz = highCutHz.load(),
                                  .diffusion = diffusionPercent.load() * 0.01f,
                                  .modulation = modulationPercent.load() * 0.01f,
                                  .width = widthPercent.load() * 0.01f,
                                  .earlyLevel = earlyPercent.load() * 0.01f,
                                  .ducking = duckingPercent.load() * 0.01f,
                                  .freeze = freeze.load() > 0.5f });

    const auto wet = mixPercent.load() * 0.01f;
    const auto dry = 1.0f - wet;
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    const auto total = static_cast<std::size_t> (buffer.getNumSamples());

    // In Stücken der vorbereiteten Puffergröße: Der Host darf ausnahmsweise größere Blöcke schicken.
    for (std::size_t start = 0; start < total; start += wetLeft.size())
    {
        const auto count = std::min (wetLeft.size(), total - start);
        const std::span<const float> inLeft (left + start, count);
        const std::span<const float> inRight (right + start, count);
        const std::span<float> outLeft (wetLeft.data(), count);
        const std::span<float> outRight (wetRight.data(), count);

        if (classic)
            classicReverb.process (inLeft, inRight, outLeft, outRight);
        else
            roomReverb.process (inLeft, inRight, outLeft, outRight);

        for (std::size_t i = 0; i < count; ++i)
        {
            left[start + i] = dry * left[start + i] + wet * wetLeft[i];
            right[start + i] = dry * right[start + i] + wet * wetRight[i];
        }
    }
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription ReverbProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeDecayScene (getParameterState(), { .preDelayId = "predelay", .decayId = "decay", .dampingId = "damping", .earlyId = "early", .mixId = "mix" }); },
                   .sceneHeight = 170 },
                 { .title = TRANS ("Room"),
                   .controls = { ui::knob (profileId, TRANS ("The kind of space: Room, Chamber, Hall and Cathedral grow in size, Plate is a dense metal plate without early reflections, Ambience adds space without an audible tail. Classic is the reverb of earlier versions")),
                                 ui::knob (preDelayId, TRANS ("Gap before the first reflections: separates the voice from the room")),
                                 ui::knob (decayId, TRANS ("Reverb time: how long until the tail has decayed by 60 dB")),
                                 ui::knob (sizeId, TRANS ("Room size: spacing of the reflections")),
                                 ui::knob (earlyId, TRANS ("Balance between the first reflections off the walls and the tail. Left: only tail, far away. Right: only reflections, close and dry")) } },
                 { .title = TRANS ("Tone"),
                   .controls = { ui::knob (dampingId, TRANS ("Highs decay faster: lower = darker, warmer")),
                                 ui::knob (bassDecayId, TRANS ("Reverb time of the bass against the mids. Above 100 %: big and warm. Below: tight, does not boom")),
                                 ui::knob (lowCutId, TRANS ("Keeps bass out of the reverb so it does not boom")),
                                 ui::knob (highCutId, TRANS ("Removes highs from the whole reverb, also from the first reflections")) } },
                 { .title = TRANS ("Character"),
                   .controls = { ui::knob (diffusionId, TRANS ("Density: low = single echoes, high = smooth cloud")),
                                 ui::knob (modulationId, TRANS ("Slight movement against a metallic sound")),
                                 ui::knob (widthId, TRANS ("Stereo width of the reverb")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (duckingId, TRANS ("Lowers the reverb while the signal plays and lets it bloom in the gaps: lots of space without washing out the voice")),
                                 ui::knob (freezeId, TRANS ("Holds the current tail endlessly and takes no new input")),
                                 ui::knob (mixId, TRANS ("Amount of reverb. On an FX track (send) use 100 %")) } } } };
}
// clang-format on

} // namespace fk::plugins
