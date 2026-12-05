#include "fk/plugins/ClipperProcessor.h"
#include "fk/plugins/CompressorProcessor.h"
#include "fk/plugins/LimiterProcessor.h"
#include "fk/plugins/MassProcessor.h"
#include "fk/plugins/MultibandCompressorProcessor.h"
#include "fk/plugins/PluginCatalog.h"
#include "fk/plugins/TubeCompressorProcessor.h"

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

void fillSine (juce::AudioBuffer<float>& buffer, float amplitude, int& phase)
{
    for (int i = 0; i < buffer.getNumSamples(); ++i, ++phase)
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample (
                channel, i, amplitude * std::sin (2.0f * 3.14159265f * 440.0f * static_cast<float> (phase) / 48000.0f));
}
} // namespace

TEST_CASE ("FK Clipper: steht im Katalog", "[plugins][clipper]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    const auto descriptions = fk::plugins::PluginCatalog::getDescriptions();
    const auto found = std::ranges::find_if (descriptions, [] (const auto& d) { return d.name == "FK Clipper"; });
    REQUIRE (found != descriptions.end());
    REQUIRE (fk::plugins::PluginCatalog::createInstance (*found) != nullptr);
}

TEST_CASE ("FK Clipper: kappt auf das Ceiling und lässt Leises unverändert", "[plugins][clipper]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    fk::plugins::ClipperProcessor clipper;
    setValue (clipper, "ceiling", -6.0f);
    setValue (clipper, "softness", 0.0f);
    setValue (clipper, "oversampling", 0.0f); // aus: die Grenze gilt genau
    clipper.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    int phase = 0;

    for (int block = 0; block < 10; ++block)
    {
        fillSine (buffer, 1.0f, phase);
        clipper.processBlock (buffer, midi);
    }

    REQUIRE (buffer.getMagnitude (0, 0, 512) == Catch::Approx (0.5012f).margin (0.001f));
    REQUIRE (clipper.getGainReductionDb() == Catch::Approx (-6.0f).margin (0.1f));

    for (int block = 0; block < 10; ++block)
    {
        fillSine (buffer, 0.25f, phase);
        clipper.processBlock (buffer, midi);
    }

    REQUIRE (buffer.getMagnitude (0, 0, 512) == Catch::Approx (0.25f).margin (0.001f));
    REQUIRE (clipper.getGainReductionDb() == 0.0f);
}

TEST_CASE ("FK Clipper: gleiche Latenz bei jeder Oversampling-Stufe", "[plugins][clipper]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;

    for (const float choice : { 0.0f, 1.0f, 2.0f, 3.0f })
    {
        fk::plugins::ClipperProcessor clipper;
        setValue (clipper, "oversampling", choice);
        clipper.prepareToPlay (48000.0, 256);
        const int latency = clipper.getLatencySamples();
        REQUIRE (latency == 43);

        // Ein Impuls unter dem Ceiling kommt genau um die gemeldete Latenz verzögert heraus,
        // auch wenn der Host einen größeren Block schickt als angekündigt.
        juce::AudioBuffer<float> buffer (2, 400);
        buffer.clear();
        buffer.setSample (0, 10, 0.5f);
        juce::MidiBuffer midi;
        clipper.processBlock (buffer, midi);

        int peakIndex = 0;
        for (int i = 1; i < buffer.getNumSamples(); ++i)
            if (std::abs (buffer.getSample (0, i)) > std::abs (buffer.getSample (0, peakIndex)))
                peakIndex = i;

        REQUIRE (peakIndex == 10 + latency);
    }
}

TEST_CASE ("FK Limiter: Eingang hebt an, Ceiling hält, alte Parameter bleiben", "[plugins][dynamics2]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    fk::plugins::LimiterProcessor limiter;

    // Parameter aus früheren Projekten stehen unverändert vorn.
    REQUIRE (limiter.getParameters()[0]->getName (32) == "Ceiling");
    REQUIRE (limiter.getParameters()[1]->getName (32) == "Release");

    setValue (limiter, "ceiling", -1.0f);
    setValue (limiter, "input", 12.0f);
    limiter.prepareToPlay (48000.0, 512);
    REQUIRE (limiter.getLatencySamples() == 240);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    int phase = 0;
    float peak = 0.0f;

    for (int block = 0; block < 20; ++block)
    {
        fillSine (buffer, 0.5f, phase); // mit +12 dB wären das 2,0
        limiter.processBlock (buffer, midi);
        peak = std::max (peak, buffer.getMagnitude (0, 0, 512));
    }

    REQUIRE (peak <= 0.8913f + 1e-4f);
    REQUIRE (peak > 0.8f);
    REQUIRE (limiter.getGainReductionDb() < -5.0f);
}

TEST_CASE ("FK Compressor: Lookahead meldet Latenz, Mix 0 lässt den Pegel stehen", "[plugins][dynamics2]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    fk::plugins::CompressorProcessor compressor;

    REQUIRE (compressor.getParameters()[0]->getName (32) == "Threshold");
    REQUIRE (compressor.getParameters()[6]->getName (32) == "Ext. Sidechain");

    setValue (compressor, "threshold", -30.0f);
    setValue (compressor, "ratio", 10.0f);
    setValue (compressor, "lookahead", 5.0f);
    compressor.prepareToPlay (48000.0, 512);
    REQUIRE (compressor.getLatencySamples() == 240);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    int phase = 0;

    for (int block = 0; block < 20; ++block)
    {
        fillSine (buffer, 0.5f, phase);
        compressor.processBlock (buffer, midi);
    }

    REQUIRE (buffer.getMagnitude (0, 0, 512) < 0.1f);
    REQUIRE (compressor.getGainReductionDb() < -15.0f);

    setValue (compressor, "mix", 0.0f);

    for (int block = 0; block < 20; ++block)
    {
        fillSine (buffer, 0.5f, phase);
        compressor.processBlock (buffer, midi);
    }

    REQUIRE (buffer.getMagnitude (0, 0, 512) == Catch::Approx (0.5f).margin (0.005f));

    // Auto-Makeup verschiebt die Kennlinie: bei −30 dB Threshold und Ratio 10 sind das 13,5 dB.
    const float before = compressor.transferDb (-40.0f);
    setValue (compressor, "automakeup", 1.0f);
    REQUIRE (compressor.transferDb (-40.0f) - before == Catch::Approx (13.5f).margin (0.05f));
}

TEST_CASE ("FK Tube Compressor, FK Multiband Compressor, FK Mass: im Katalog, laufen und regeln",
           "[plugins][dynamics2]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    const auto descriptions = fk::plugins::PluginCatalog::getDescriptions();

    for (const char* name : { "FK Tube Compressor", "FK Multiband Compressor", "FK Mass" })
    {
        const auto found = std::ranges::find_if (descriptions, [name] (const auto& d) { return d.name == name; });
        REQUIRE (found != descriptions.end());
        REQUIRE (fk::plugins::PluginCatalog::createInstance (*found) != nullptr);
    }

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    int phase = 0;

    SECTION ("Tube Compressor senkt ein lautes Signal ab und meldet seine Latenz")
    {
        fk::plugins::TubeCompressorProcessor compressor;
        setValue (compressor, "threshold", -30.0f);
        setValue (compressor, "ratio", 8.0f);
        compressor.prepareToPlay (48000.0, 512);
        REQUIRE (compressor.getLatencySamples() == 35);

        for (int block = 0; block < 60; ++block)
        {
            fillSine (buffer, 0.5f, phase);
            compressor.processBlock (buffer, midi);
        }

        REQUIRE (compressor.getGainReductionDb() < -12.0f);
        REQUIRE (buffer.getMagnitude (0, 0, 512) < 0.2f);
    }

    SECTION ("Multiband: 440 Hz liegt im zweiten Band, nur dieses regelt")
    {
        fk::plugins::MultibandCompressorProcessor compressor;
        setValue (compressor, "lowMidThreshold", -30.0f);
        setValue (compressor, "lowMidRatio", 10.0f);
        compressor.prepareToPlay (48000.0, 512);
        REQUIRE (compressor.getLatencySamples() == 0);

        for (int block = 0; block < 60; ++block)
        {
            fillSine (buffer, 0.5f, phase);
            compressor.processBlock (buffer, midi);
        }

        REQUIRE (compressor.getBandReductionDb (1) < -12.0f);
        REQUIRE (compressor.getBandReductionDb (3) > -1.0f);
        REQUIRE (buffer.getMagnitude (0, 0, 512) < 0.2f);
    }

    SECTION ("Mass bei 0 % ändert nichts, bei 100 % bleibt ein Dauerton im Pegel")
    {
        fk::plugins::MassProcessor mass;
        setValue (mass, "amount", 0.0f);
        mass.prepareToPlay (48000.0, 512);
        fillSine (buffer, 0.5f, phase);
        const juce::AudioBuffer<float> original (buffer);
        mass.processBlock (buffer, midi);

        for (int i = 0; i < 512; ++i)
            REQUIRE (buffer.getSample (0, i) == original.getSample (0, i));

        setValue (mass, "amount", 100.0f);

        for (int block = 0; block < 200; ++block)
        {
            fillSine (buffer, 0.5f, phase);
            mass.processBlock (buffer, midi);
        }

        REQUIRE (buffer.getMagnitude (0, 0, 512) == Catch::Approx (0.5f).margin (0.2f));
        REQUIRE (mass.getBoostDb() >= 0.0f);
    }
}

TEST_CASE ("FK Limiter: Projekt von vor True Peak lädt ohne True Peak", "[plugins][dynamics2]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    fk::plugins::LimiterProcessor fresh;
    REQUIRE (fresh.getParameterState().getRawParameterValue ("truepeak")->load() == 1.0f);

    juce::ValueTree old (fresh.getParameterState().state.getType());

    for (const char* id : { "ceiling", "release" })
    {
        juce::ValueTree parameter ("PARAM");
        parameter.setProperty ("id", id, nullptr);
        parameter.setProperty ("value", juce::String (id) == "ceiling" ? -1.0f : 50.0f, nullptr);
        old.appendChild (parameter, nullptr);
    }

    juce::MemoryBlock data;
    juce::AudioProcessor::copyXmlToBinary (*old.createXml(), data);

    fk::plugins::LimiterProcessor restored;
    restored.setStateInformation (data.getData(), static_cast<int> (data.getSize()));
    REQUIRE (restored.getParameterState().getRawParameterValue ("truepeak")->load() == 0.0f);
    REQUIRE (restored.getParameterState().getRawParameterValue ("ceiling")->load() == Catch::Approx (-1.0f));
}
