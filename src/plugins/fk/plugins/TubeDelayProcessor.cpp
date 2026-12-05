#include "fk/plugins/TubeDelayProcessor.h"

#include "fk/plugins/DelayProcessor.h"
#include "fk/plugins/ui/Scenes.h"

#include <algorithm>
#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto syncId = "sync";
constexpr auto timeId = "time";
constexpr auto noteId = "note";
constexpr auto feedbackId = "feedback";
constexpr auto driveId = "drive";
constexpr auto toneId = "tone";
constexpr auto wowFlutterId = "wowflutter";
constexpr auto mixId = "mix";

std::unique_ptr<juce::AudioParameterFloat> floatParameter (
    const char* id, const juce::String& name, juce::NormalisableRange<float> range, float value, const char* unit)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, range, value, juce::AudioParameterFloatAttributes().withLabel (unit));
}
} // namespace

TubeDelayProcessor::TubeDelayProcessor()
    : InternalPlugin (info(), createLayout())
    , sync (parameter (syncId))
    , timeMs (parameter (timeId))
    , note (parameter (noteId))
    , feedbackPercent (parameter (feedbackId))
    , driveDb (parameter (driveId))
    , toneHz (parameter (toneId))
    , wowFlutterPercent (parameter (wowFlutterId))
    , mixPercent (parameter (mixId))
{
}

InternalPlugin::Info TubeDelayProcessor::info()
{
    return { .name = "FK Tube Delay", .category = "Raum", .uniqueId = 0x464b000f };
}

juce::AudioProcessorValueTreeState::ParameterLayout TubeDelayProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { syncId, 1 }, TRANS ("Sync"), true));
    layout.add (floatParameter (timeId, TRANS ("Time"), { 1.0f, 2000.0f, 0.1f, 0.4f }, 375.0f, "ms"));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { noteId, 1 },
                                                              TRANS ("Note"),
                                                              DelayProcessor::noteNames(),
                                                              DelayProcessor::defaultNoteIndex));
    layout.add (floatParameter (feedbackId, TRANS ("Feedback"), { 0.0f, 110.0f, 1.0f }, 40.0f, "%"));
    layout.add (floatParameter (driveId, TRANS ("Drive"), { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    layout.add (floatParameter (toneId, TRANS ("Tone"), { 800.0f, 8000.0f, 1.0f, 0.5f }, 3500.0f, "Hz"));
    layout.add (floatParameter (wowFlutterId, TRANS ("Wow & Flutter"), { 0.0f, 100.0f, 1.0f }, 20.0f, "%"));
    layout.add (floatParameter (mixId, TRANS ("Mix"), { 0.0f, 100.0f, 1.0f }, 30.0f, "%"));
    return layout;
}

void TubeDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    delay.prepare (sampleRate);
    wetLeft.assign (static_cast<std::size_t> (std::max (samplesPerBlock, 1)), 0.0f);
    wetRight.assign (wetLeft.size(), 0.0f);
}

void TubeDelayProcessor::releaseResources()
{
    delay.reset();
}

double TubeDelayProcessor::getTailLengthSeconds() const
{
    // Bis die Rückkopplung unter −60 dB ist; ab 95 % rechnen wir mit einem festen, langen Ausklang.
    const auto feedback = std::clamp (static_cast<double> (feedbackPercent.load()) * 0.01, 0.0, 0.95);
    const auto repeats = feedback > 0.001 ? std::log (0.001) / std::log (feedback) : 1.0;
    return static_cast<double> (getDelaySeconds()) * (repeats + 1.0);
}

float TubeDelayProcessor::getDelaySeconds() const noexcept
{
    const auto current = currentDelaySeconds.load();
    return current > 0.0f ? current : computeDelaySeconds (120.0);
}

float TubeDelayProcessor::computeDelaySeconds (double bpm) const noexcept
{
    return sync.load() > 0.5f
               ? static_cast<float> (DelayProcessor::noteLengthInQuarters (static_cast<int> (note.load())) * 60.0 / bpm)
               : timeMs.load() * 0.001f;
}

void TubeDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || wetLeft.empty())
        return;

    // Tempo vom Host; ohne Wiedergabeposition 120 BPM.
    double bpm = 120.0;

    if (auto* hostPlayHead = getPlayHead())
        if (const auto position = hostPlayHead->getPosition())
            if (const auto hostBpm = position->getBpm(); hostBpm && *hostBpm > 0.0)
                bpm = *hostBpm;

    const auto seconds = computeDelaySeconds (bpm);
    currentDelaySeconds.store (seconds);

    delay.setSettings ({ .delaySeconds = seconds,
                         .feedback = feedbackPercent.load() * 0.01f,
                         .driveDb = driveDb.load(),
                         .toneHz = toneHz.load(),
                         .wowFlutter = wowFlutterPercent.load() * 0.01f });

    const auto wet = mixPercent.load() * 0.01f;
    const auto dry = 1.0f - wet;
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    const auto total = static_cast<std::size_t> (buffer.getNumSamples());

    for (std::size_t start = 0; start < total; start += wetLeft.size())
    {
        const auto count = std::min (wetLeft.size(), total - start);
        delay.process (std::span<const float> (left + start, count),
                       std::span<const float> (right + start, count),
                       std::span<float> (wetLeft.data(), count),
                       std::span<float> (wetRight.data(), count));

        for (std::size_t i = 0; i < count; ++i)
        {
            left[start + i] = dry * left[start + i] + wet * wetLeft[i];
            right[start + i] = dry * right[start + i] + wet * wetRight[i];
        }
    }
}

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off
ui::PanelDescription TubeDelayProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeEchoScene (getParameterState(), { .readDelaySeconds = [this] { return getDelaySeconds(); }, .timeId = "time", .syncId = "sync", .noteId = "note", .feedbackId = "feedback", .pingPongId = {}, .rightRatioId = {}, .mixId = "mix" }); },
                   .sceneHeight = 170 },
                 { .title = TRANS ("Time"),
                   .controls = { ui::knob (syncId, TRANS ("Time in the project's tempo (note value) instead of milliseconds")),
                                 ui::knob (noteId, TRANS ("Note value when synced: . = dotted, T = triplet")),
                                 ui::knob (timeId, TRANS ("Time in milliseconds when Sync is off")),
                                 ui::status ([this] { return juce::String (juce::roundToInt (getDelaySeconds() * 1000.0f)) + " ms"; }) } },
                 { .title = TRANS ("Tape and tube"),
                   .controls = { ui::knob (feedbackId, TRANS ("How much of the echo is fed back. Above 100 % the echo builds up by itself and the tube holds it at a steady level")),
                                 ui::knob (driveId, TRANS ("How hard the tube in the feedback path is driven: each repeat gets denser and richer in overtones")),
                                 ui::knob (toneId, TRANS ("Each repeat loses highs above this frequency, like tape")),
                                 ui::knob (wowFlutterId, TRANS ("Uneven tape speed: the pitch of the echoes wavers slightly and they spread across the stereo field")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (mixId, TRANS ("Amount of echo. On an FX track (send) use 100 %")) } } } };
}
// clang-format on

} // namespace fk::plugins
