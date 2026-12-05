#include "fk/plugins/PluginCatalog.h"
#include "fk/plugins/ToolProcessors.h"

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

/// Schickt blocks Blöcke Sinus durch das Plugin und liefert die Amplitude im letzten Block
/// (aus dem Effektivwert: bei hohen Tönen trifft kein Abtastwert sicher die Spitze).
float runSine (juce::AudioProcessor& plugin, float frequency, float amplitude, int blocks)
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    int phase = 0;

    for (int block = 0; block < blocks; ++block)
    {
        for (int i = 0; i < 512; ++i, ++phase)
        {
            const float sample =
                amplitude * std::sin (2.0f * 3.14159265f * frequency * static_cast<float> (phase) / 48000.0f);
            buffer.setSample (0, i, sample);
            buffer.setSample (1, i, sample);
        }

        plugin.processBlock (buffer, midi);
    }

    return buffer.getRMSLevel (0, 0, 512) * std::sqrt (2.0f);
}
} // namespace

TEST_CASE ("Werkzeuge der zweiten Welle: im Katalog und wirksam", "[plugins][tools]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    const auto descriptions = fk::plugins::PluginCatalog::getDescriptions();

    for (const char* name : { "FK De-Esser", "FK Transient Shaper", "FK Tape", "FK Tuner", "FK Meter" })
    {
        const auto found = std::ranges::find_if (descriptions, [name] (const auto& d) { return d.name == name; });
        REQUIRE (found != descriptions.end());
        REQUIRE (fk::plugins::PluginCatalog::createInstance (*found) != nullptr);
    }

    SECTION ("De-Esser senkt einen lauten hohen Ton um Range")
    {
        fk::plugins::DeEsserProcessor deEsser;
        setValue (deEsser, "frequency", 4000.0f);
        setValue (deEsser, "threshold", -40.0f);
        setValue (deEsser, "range", 12.0f);
        deEsser.prepareToPlay (48000.0, 512);
        const float level = runSine (deEsser, 12000.0f, 0.5f, 40);
        REQUIRE (level == Catch::Approx (0.5f * 0.251f).margin (0.02f));
        REQUIRE (deEsser.getGainReductionDb() == Catch::Approx (-12.0f).margin (0.1f));
    }

    SECTION ("Transient Shaper lässt einen Dauerton in Ruhe")
    {
        fk::plugins::TransientShaperProcessor shaper;
        setValue (shaper, "attack", 100.0f);
        shaper.prepareToPlay (48000.0, 512);
        REQUIRE (runSine (shaper, 440.0f, 0.5f, 200) == Catch::Approx (0.5f).margin (0.05f));
    }

    SECTION ("Tape meldet seine Latenz und hält laute Signale unter dem Eingang")
    {
        fk::plugins::TapeProcessor tape;
        setValue (tape, "drive", 18.0f);
        tape.prepareToPlay (48000.0, 512);
        REQUIRE (tape.getLatencySamples() == 41);
        const float level = runSine (tape, 440.0f, 0.9f, 40);
        REQUIRE (level < 0.9f);
        REQUIRE (level > 0.1f);
    }

    SECTION ("Tuner: Note, Cent und Kammerton; Mute schaltet stumm")
    {
        using fk::plugins::TunerProcessor;
        REQUIRE (TunerProcessor::readingFor (440.0f, 440.0f).name == "A4");
        REQUIRE (TunerProcessor::readingFor (440.0f, 440.0f).cents == Catch::Approx (0.0f).margin (0.01f));
        REQUIRE (TunerProcessor::readingFor (82.41f, 440.0f).name == "E2");
        REQUIRE (TunerProcessor::readingFor (261.63f, 440.0f).name == "C4");
        REQUIRE (TunerProcessor::readingFor (445.0f, 440.0f).cents == Catch::Approx (19.56f).margin (0.1f));
        REQUIRE (TunerProcessor::readingFor (440.0f, 432.0f).cents > 30.0f);
        REQUIRE_FALSE (TunerProcessor::readingFor (0.0f, 440.0f).hasNote);

        TunerProcessor tuner;
        tuner.prepareToPlay (48000.0, 512);
        REQUIRE (
            runSine (tuner, 110.0f, 0.3f, 60) ==
            Catch::Approx (0.3f).margin (0.03f)); // läuft unverändert durch (der Block enthält keine ganze Periode)
        const auto reading = tuner.getReading();
        REQUIRE (reading.hasNote);
        REQUIRE (reading.name == "A2");
        REQUIRE (std::abs (reading.cents) < 5.0f);

        setValue (tuner, "mute", 1.0f);
        REQUIRE (runSine (tuner, 110.0f, 0.3f, 4) == 0.0f);
    }

    SECTION ("Meter: Normton ergibt −23 LUFS, Reset beginnt neu, das Signal bleibt")
    {
        fk::plugins::MeterProcessor meter;
        meter.prepareToPlay (48000.0, 512);
        const float amplitude = std::pow (10.0f, -23.0f / 20.0f);
        REQUIRE (runSine (meter, 997.0f, amplitude, 600) == Catch::Approx (amplitude).margin (0.001f));
        REQUIRE (meter.getIntegratedLufs() == Catch::Approx (-23.0f).margin (0.15f));
        REQUIRE (meter.getMomentaryLufs() == Catch::Approx (-23.0f).margin (0.15f));
        REQUIRE (meter.getTruePeakDb() == Catch::Approx (-23.0f).margin (0.3f));
        REQUIRE (meter.getCorrelation() == Catch::Approx (1.0f).margin (0.01f));

        meter.resetMeasurement();
        runSine (meter, 997.0f, amplitude * 0.1f, 200);
        REQUIRE (meter.getIntegratedLufs() == Catch::Approx (-43.0f).margin (0.3f));
    }
}
