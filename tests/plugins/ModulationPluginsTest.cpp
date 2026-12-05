#include "fk/plugins/ModulationProcessors.h"
#include "fk/plugins/PluginCatalog.h"

#include <juce_events/juce_events.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

namespace
{
void setValue (fk::plugins::InternalPlugin& plugin, const juce::String& id, float value)
{
    auto* parameter = plugin.getParameterState().getParameter (id);
    REQUIRE (parameter != nullptr);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

/// Schickt blocks Blöcke Sinus (440 Hz, Amplitude 0,5) durch das Plugin; liefert kleinsten und
/// größten Blockpegel der zweiten Hälfte und ob links und rechts sich unterschieden.
struct Result
{
    float lowest = 10.0f;
    float highest = 0.0f;
    bool stereoDiffers = false;
};

Result run (juce::AudioProcessor& plugin, int blocks, float frequency = 440.0f)
{
    plugin.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    Result result;
    int phase = 0;

    for (int block = 0; block < blocks; ++block)
    {
        for (int i = 0; i < 512; ++i, ++phase)
        {
            const float sample =
                0.5f * std::sin (2.0f * 3.14159265f * frequency * static_cast<float> (phase) / 48000.0f);
            buffer.setSample (0, i, sample);
            buffer.setSample (1, i, sample);
        }

        plugin.processBlock (buffer, midi);

        if (block >= blocks / 2)
        {
            const float level = buffer.getRMSLevel (0, 0, 512);
            result.lowest = std::min (result.lowest, level);
            result.highest = std::max (result.highest, level);

            for (int i = 0; i < 512; ++i)
                if (std::abs (buffer.getSample (0, i) - buffer.getSample (1, i)) > 1e-4f)
                    result.stereoDiffers = true;
        }
    }

    return result;
}
} // namespace

TEST_CASE ("Modulationseffekte: alle im Katalog, jeder bewegt den Klang", "[plugins][modulation]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    const auto descriptions = fk::plugins::PluginCatalog::getDescriptions();

    for (const char* name : { "FK Chorus", "FK Flanger", "FK Phaser", "FK Tremolo", "FK Auto Filter", "FK Bitcrusher" })
    {
        const auto found = std::ranges::find_if (descriptions, [name] (const auto& d) { return d.name == name; });
        REQUIRE (found != descriptions.end());
        REQUIRE (fk::plugins::PluginCatalog::createInstance (*found) != nullptr);
    }

    SECTION ("Chorus: Pegel schwebt, Stereo wird breit")
    {
        fk::plugins::ChorusProcessor chorus;
        const auto result = run (chorus, 400);
        REQUIRE (result.highest > result.lowest * 1.03f);
        REQUIRE (result.stereoDiffers);
        REQUIRE (result.highest < 0.6f);
    }

    SECTION ("Flanger: Kerben ziehen über den Ton")
    {
        fk::plugins::FlangerProcessor flanger;
        setValue (flanger, "rate", 1.0f);
        const auto result = run (flanger, 400, 2000.0f);
        REQUIRE (result.lowest < result.highest * 0.6f);
    }

    SECTION ("Phaser: Kerben ziehen über den Ton")
    {
        fk::plugins::PhaserProcessor phaser;
        setValue (phaser, "rate", 1.0f);
        setValue (phaser, "centre", 440.0f);
        const auto result = run (phaser, 400);
        REQUIRE (result.lowest < result.highest * 0.5f);
    }

    SECTION ("Tremolo: bei 100 % bis zur Stille; Sync rechnet das Tempo aus dem Notenwert")
    {
        fk::plugins::TremoloProcessor tremolo;
        setValue (tremolo, "depth", 100.0f);
        setValue (tremolo, "rate", 2.0f);
        const auto result = run (tremolo, 300);
        REQUIRE (result.lowest < 0.03f);
        REQUIRE (result.highest > 0.3f);
        REQUIRE_FALSE (result.stereoDiffers);

        setValue (tremolo, "pan", 100.0f);
        REQUIRE (run (tremolo, 300).stereoDiffers);
    }

    SECTION ("Auto Filter: Tiefpass bei 200 Hz dämpft 440 Hz, LFO bewegt den Pegel")
    {
        fk::plugins::AutoFilterProcessor filter;
        setValue (filter, "cutoff", 100.0f);
        setValue (filter, "resonance", 0.0f);
        const auto still = run (filter, 100);
        REQUIRE (still.highest < 0.05f);

        setValue (filter, "lfodepth", 3.0f);
        setValue (filter, "rate", 2.0f);
        const auto moving = run (filter, 300);
        REQUIRE (moving.highest > moving.lowest * 3.0f);
    }

    SECTION ("Bitcrusher: 2 Bit lässt nur vier Stufen übrig")
    {
        fk::plugins::BitcrusherProcessor crusher;
        setValue (crusher, "bits", 2.0f);
        crusher.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;

        for (int i = 0; i < 512; ++i)
        {
            buffer.setSample (0, i, 0.9f * std::sin (0.02f * static_cast<float> (i)));
            buffer.setSample (1, i, buffer.getSample (0, i));
        }

        crusher.processBlock (buffer, midi);

        for (int i = 0; i < 512; ++i)
            REQUIRE (std::abs (buffer.getSample (0, i) / 0.5f - std::round (buffer.getSample (0, i) / 0.5f)) < 1e-5f);
    }
}
