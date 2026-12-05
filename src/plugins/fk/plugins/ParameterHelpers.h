#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace fk::plugins
{

/// Kurzschreibweisen für createLayout(): ein Parameter je Zeile statt je Absatz.

[[nodiscard]] inline std::unique_ptr<juce::AudioParameterFloat> floatParameter (const juce::String& id,
                                                                                const juce::String& name,
                                                                                juce::NormalisableRange<float> range,
                                                                                float value,
                                                                                const char* unit)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, range, value, juce::AudioParameterFloatAttributes().withLabel (unit));
}

[[nodiscard]] inline std::unique_ptr<juce::AudioParameterFloat> percentParameter (
    const juce::String& id, const juce::String& name, float value, float minimum = 0.0f, float maximum = 100.0f)
{
    return floatParameter (id, name, { minimum, maximum, 1.0f }, value, "%");
}

[[nodiscard]] inline std::unique_ptr<juce::AudioParameterBool>
boolParameter (const juce::String& id, const juce::String& name, bool value)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, value);
}

[[nodiscard]] inline std::unique_ptr<juce::AudioParameterChoice>
choiceParameter (const juce::String& id, const juce::String& name, const juce::StringArray& choices, int value)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, choices, value);
}

/// Tempo des Hosts in BPM; ohne Wiedergabeposition 120.
[[nodiscard]] inline double hostBpm (juce::AudioProcessor& processor)
{
    if (auto* playHead = processor.getPlayHead())
        if (const auto position = playHead->getPosition())
            if (const auto bpm = position->getBpm(); bpm && *bpm > 0.0)
                return *bpm;

    return 120.0;
}

} // namespace fk::plugins
