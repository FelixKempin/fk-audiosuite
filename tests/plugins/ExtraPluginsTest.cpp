#include "fk/plugins/ExtraProcessors.h"
#include "fk/plugins/PluginCatalog.h"

#include <juce_audio_formats/juce_audio_formats.h>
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

/// Schickt blocks Blöcke Sinus durch das Plugin; liefert die Amplitude im letzten Block (aus dem
/// Effektivwert über zehn ganze Perioden bei 937,5 Hz) und ob links und rechts sich unterschieden.
struct Result
{
    float amplitude = 0.0f;
    bool stereoDiffers = false;
};

Result runSine (juce::AudioProcessor& plugin, float amplitude, int blocks, float frequency = 937.5f)
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    Result result;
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

    result.amplitude = buffer.getRMSLevel (0, 0, 512) * std::sqrt (2.0f);

    for (int i = 0; i < 512; ++i)
        if (std::abs (buffer.getSample (0, i) - buffer.getSample (1, i)) > 1e-4f)
            result.stereoDiffers = true;

    return result;
}
} // namespace

TEST_CASE ("Dritte Welle: alle im Katalog und wirksam", "[plugins][extra]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    const auto descriptions = fk::plugins::PluginCatalog::getDescriptions();

    for (const char* name : { "FK Expander",
                              "FK Dynamic EQ",
                              "FK Rotary",
                              "FK Pitch Shifter",
                              "FK Test Generator",
                              "FK Channel Strip",
                              "FK Convolution Reverb" })
    {
        const auto found = std::ranges::find_if (descriptions, [name] (const auto& d) { return d.name == name; });
        REQUIRE (found != descriptions.end());
        REQUIRE (fk::plugins::PluginCatalog::createInstance (*found) != nullptr);
    }

    SECTION ("Expander drückt Leises weg und lässt Lautes stehen")
    {
        fk::plugins::ExpanderProcessor expander;
        setValue (expander, "threshold", -30.0f);
        setValue (expander, "ratio", 4.0f);
        expander.prepareToPlay (48000.0, 512);
        REQUIRE (runSine (expander, 0.5f, 60).amplitude == Catch::Approx (0.5f).margin (0.02f));
        REQUIRE (runSine (expander, 0.005f, 200).amplitude < 0.001f);
        REQUIRE (expander.getGainReductionDb() < -15.0f);
    }

    SECTION ("Dynamic EQ senkt das Band nur bei lautem Signal")
    {
        fk::plugins::DynamicEqProcessor eq;
        setValue (eq, "band1Freq", 937.0f);
        setValue (eq, "band1Threshold", -30.0f);
        setValue (eq, "band1Range", -12.0f);
        eq.prepareToPlay (48000.0, 512);
        REQUIRE (runSine (eq, 0.005f, 100).amplitude == Catch::Approx (0.005f).margin (0.0005f));
        REQUIRE (runSine (eq, 0.5f, 100).amplitude < 0.5f * 0.35f);
        REQUIRE (eq.getDynamicGainDb (0) == Catch::Approx (-12.0f).margin (0.5f));
        REQUIRE (eq.getDynamicGainDb (1) == Catch::Approx (0.0f).margin (0.01f));
    }

    SECTION ("Rotary macht aus Mono Stereo")
    {
        fk::plugins::RotaryProcessor rotary;
        setValue (rotary, "speed", 2.0f);
        rotary.prepareToPlay (48000.0, 512);
        const auto result = runSine (rotary, 0.3f, 400, 2000.0f);
        REQUIRE (result.stereoDiffers);
        REQUIRE (result.amplitude > 0.03f);
        REQUIRE (result.amplitude < 0.6f);
    }

    SECTION ("Pitch Shifter: bei 0 Halbtönen bleibt der Pegel, eine Oktave höher bleibt er in der Größenordnung")
    {
        fk::plugins::PitchShifterProcessor shifter;
        shifter.prepareToPlay (48000.0, 512);
        REQUIRE (runSine (shifter, 0.4f, 200).amplitude == Catch::Approx (0.4f).margin (0.04f));
        setValue (shifter, "semitones", 12.0f);
        const float shifted = runSine (shifter, 0.4f, 200).amplitude;
        REQUIRE (shifted > 0.2f);
        REQUIRE (shifted < 0.5f);
    }

    SECTION ("Test Generator: aus lässt das Signal durch, ein ersetzt es")
    {
        fk::plugins::TestGeneratorProcessor generator;
        generator.prepareToPlay (48000.0, 512);
        REQUIRE (runSine (generator, 0.25f, 10).amplitude == Catch::Approx (0.25f).margin (0.01f));
        setValue (generator, "on", 1.0f);
        setValue (generator, "level", -20.0f);
        setValue (generator, "frequency", 1000.0f);
        REQUIRE (runSine (generator, 0.0f, 50).amplitude == Catch::Approx (0.1f).margin (0.01f));
    }

    SECTION ("Channel Strip: alle Stufen aus ist das Original (um die Latenz verzögert), EQ und Limiter wirken")
    {
        fk::plugins::ChannelStripProcessor strip;
        setValue (strip, "compOn", 0.0f);
        strip.prepareToPlay (48000.0, 512);
        REQUIRE (strip.getLatencySamples() == 240);
        REQUIRE (runSine (strip, 0.25f, 40).amplitude == Catch::Approx (0.25f).margin (0.003f));

        setValue (strip, "eqLowMidFreq", 937.0f);
        setValue (strip, "eqLowMidGain", 6.0f);
        REQUIRE (runSine (strip, 0.25f, 60).amplitude == Catch::Approx (0.5f).margin (0.02f));

        setValue (strip, "limOn", 1.0f);
        setValue (strip, "limCeiling", -12.0f);
        REQUIRE (runSine (strip, 0.25f, 60).amplitude < 0.27f);
        REQUIRE (strip.getLimiterReductionDb() < -3.0f);

        setValue (strip, "compOn", 1.0f);
        setValue (strip, "compThreshold", -40.0f);
        setValue (strip, "compRatio", 10.0f);
        runSine (strip, 0.25f, 60);
        REQUIRE (strip.getCompressorReductionDb() < -10.0f);
    }

    SECTION ("Convolution Reverb: ohne Datei unverändert; mit einer Impulsantwort (ein Echo nach 10 ms) kommt das Echo")
    {
        fk::plugins::ConvolutionReverbProcessor reverb;
        reverb.prepareToPlay (48000.0, 512);
        REQUIRE (runSine (reverb, 0.25f, 20).amplitude == Catch::Approx (0.25f).margin (0.003f));

        // Impulsantwort als WAV schreiben: Stille, dann ein einzelner Wert bei 480 Samples.
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fk-ir-test.wav");
        file.deleteFile();
        {
            juce::AudioBuffer<float> impulse (2, 960);
            impulse.clear();
            impulse.setSample (0, 480, 1.0f);
            impulse.setSample (1, 480, 1.0f);
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
            auto writer = wav.createWriterFor (
                stream,
                juce::AudioFormatWriterOptions {}.withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (24));
            REQUIRE (writer != nullptr);
            REQUIRE (writer->writeFromAudioSampleBuffer (impulse, 0, 960));
        }

        REQUIRE_FALSE (reverb.loadImpulseResponse (juce::File ("/nicht/vorhanden.wav")));
        REQUIRE (reverb.loadImpulseResponse (file));
        REQUIRE (reverb.getImpulseResponseFile() == file);
        REQUIRE (reverb.getTailLengthSeconds() == Catch::Approx (0.02).margin (0.001));

        // Der Zustand trägt die Datei: Ein zweites Plugin lädt sie beim Wiederherstellen.
        juce::MemoryBlock state;
        reverb.getStateInformation (state);
        fk::plugins::ConvolutionReverbProcessor restored;
        restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        REQUIRE (restored.getImpulseResponseFile() == file);

        // Mix 100 %: Ein Tonstoß kommt als Echo heraus (die Faltung lädt im Hintergrund; ein paar Blöcke warten).
        setValue (reverb, "mix", 100.0f);
        setValue (reverb, "lowcut", 20.0f);
        juce::Thread::sleep (300);
        const float echo = runSine (reverb, 0.25f, 100).amplitude;
        // JUCE normalisiert jede Impulsantwort auf dieselbe Energie; ein Einzelimpuls kommt mit Faktor 0,125 heraus.
        REQUIRE (echo == Catch::Approx (0.25f * 0.125f).margin (0.005f));
        file.deleteFile();
    }
}
