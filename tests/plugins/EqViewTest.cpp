#include "fk/plugins/EqProcessor.h"
#include "fk/plugins/GraphicEqProcessor.h"
#include "fk/plugins/GraphicEqView.h"
#include "fk/plugins/ui/BandHandles.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace fk::plugins;

TEST_CASE ("EqProcessor: Frequenzgang folgt den Parametern", "[plugins][eq]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser; // APVTS meldet Änderungen über einen Timer
    EqProcessor eq;
    eq.prepareToPlay (48000.0, 512);
    auto& parameters = eq.getParameterState();

    // Alle Bänder neutral: 0 dB überall.
    REQUIRE (eq.getMagnitudeDb (100.0f) == Catch::Approx (0.0).margin (0.05));
    REQUIRE (eq.getMagnitudeDb (5000.0f) == Catch::Approx (0.0).margin (0.05));

    // Low Mid (Glocke bei 400 Hz) um 6 dB anheben: an der Mittenfrequenz +6, weit weg kaum etwas.
    auto* gain = parameters.getParameter ("lowMidGain");
    REQUIRE (gain != nullptr);
    gain->setValueNotifyingHost (gain->convertTo0to1 (6.0f));

    REQUIRE (eq.getMagnitudeDb (400.0f) == Catch::Approx (6.0).margin (0.1));
    REQUIRE (eq.getMagnitudeDb (8000.0f) == Catch::Approx (0.0).margin (0.3));

    // Hochpass ein: unterhalb der Eckfrequenz fällt es ab.
    auto* highPass = parameters.getParameter ("hpOn");
    highPass->setValueNotifyingHost (1.0f);
    REQUIRE (eq.getMagnitudeDb (20.0f) < -20.0f);
}

TEST_CASE ("BandHandles: Griff folgt dem Parameter über die Skala", "[plugins][ui]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    EqProcessor eq;
    auto& parameters = eq.getParameterState();

    ui::BandHandles handles;
    handles.setBounds (0, 0, 1000, 480);
    ui::FrequencyScale scale;
    scale.bounds = { 0.0f, 0.0f, 1000.0f, 480.0f };
    handles.setScale (scale);

    handles.addHandle (*parameters.getParameter ("lowMidFreq"),
                       parameters.getParameter ("lowMidGain"),
                       parameters.getParameter ("lowMidQ"),
                       juce::Colours::white,
                       "2");
    REQUIRE (handles.getNumHandles() == 1);

    const auto before = handles.getHandleCentre (0);
    REQUIRE (before.x == Catch::Approx (scale.xForHz (400.0f)));
    REQUIRE (before.y == Catch::Approx (scale.yForDb (0.0f)));

    int changes = 0;
    handles.onChanged = [&changes] { ++changes; };

    auto* frequency = parameters.getParameter ("lowMidFreq");
    frequency->setValueNotifyingHost (frequency->convertTo0to1 (4000.0f));
    auto* gain = parameters.getParameter ("lowMidGain");
    gain->setValueNotifyingHost (gain->convertTo0to1 (-12.0f));

    const auto after = handles.getHandleCentre (0);
    REQUIRE (after.x > before.x);
    REQUIRE (after.y > before.y); // -12 dB liegt unterhalb der Nulllinie
    REQUIRE (after.x == Catch::Approx (scale.xForHz (4000.0f)).margin (0.5));
    REQUIRE (changes == 2);
}

TEST_CASE ("EqProcessor: alte Parameter stehen vorn, neutral ist bitgleich, neue Bänder wirken", "[plugins][eq]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    EqProcessor eq;

    // Reihenfolge und IDs des früheren 4-Band-EQ: Hochpass, dann Low, Low Mid, High Mid, High.
    const juce::StringArray expected { "hpOn",       "hpFreq",     "lowFreq",  "lowGain",     "lowQ",
                                       "lowMidFreq", "lowMidGain", "lowMidQ",  "highMidFreq", "highMidGain",
                                       "highMidQ",   "highFreq",   "highGain", "highQ" };

    for (int i = 0; i < expected.size(); ++i)
    {
        auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (eq.getParameters()[i]);
        REQUIRE (parameter != nullptr);
        REQUIRE (parameter->getParameterID() == expected[i]);
    }

    eq.prepareToPlay (48000.0, 256);
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;

    for (int i = 0; i < 256; ++i)
    {
        buffer.setSample (0, i, std::sin (0.05f * static_cast<float> (i)));
        buffer.setSample (1, i, std::cos (0.11f * static_cast<float> (i)));
    }

    const juce::AudioBuffer<float> original (buffer);
    eq.processBlock (buffer, midi);

    for (int i = 0; i < 256; ++i)
    {
        REQUIRE (buffer.getSample (0, i) == original.getSample (0, i));
        REQUIRE (buffer.getSample (1, i) == original.getSample (1, i));
    }

    // Ein neues Band als Kerbe, der Tiefpass mit 48 dB je Oktave.
    auto& parameters = eq.getParameterState();
    const auto set = [&parameters] (const char* id, float value)
    {
        auto* parameter = parameters.getParameter (id);
        REQUIRE (parameter != nullptr);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    set ("band7Type", 3.0f);
    set ("band7Freq", 1000.0f);
    REQUIRE (eq.getMagnitudeDb (1000.0f) < -30.0f);

    set ("lpOn", 1.0f);
    set ("lpFreq", 2000.0f);
    set ("lpSlope", 2.0f);
    REQUIRE (eq.getMagnitudeDb (4000.0f) == Catch::Approx (-48.0).margin (2.0));

    // Acht Bänder plus Hoch- und Tiefpass für die Griffe.
    REQUIRE (EqProcessor::describeBands().size() == 10);
}

TEST_CASE ("FK Graphic EQ: zwei Plugins, Beschriftung, Fader wirkt und Ansicht folgt", "[plugins][eq]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    REQUIRE (GraphicEqProcessor::bandLabel (10, 0) == "31");
    REQUIRE (GraphicEqProcessor::bandLabel (10, 5) == "1k");
    REQUIRE (GraphicEqProcessor::bandLabel (30, 17) == "1k25");
    REQUIRE (GraphicEqProcessor::bandLabel (30, 27) == "12k5");

    for (const std::size_t bandCount : { std::size_t { 10 }, std::size_t { 30 } })
    {
        GraphicEqProcessor eq (bandCount);
        REQUIRE (eq.getName() == (bandCount == 10 ? "FK Graphic EQ 10" : "FK Graphic EQ 30"));
        REQUIRE (eq.getParameters().size() == static_cast<int> (bandCount) + 1);

        GraphicEqView view (eq);
        view.setBounds (0, 0, 800, 220);
        REQUIRE (view.getNumBands() == static_cast<int> (bandCount));

        auto* gain =
            eq.getParameterState().getParameter (GraphicEqProcessor::bandParameterId (bandCount == 10 ? 5 : 16));
        gain->setValueNotifyingHost (gain->convertTo0to1 (9.0f));
        REQUIRE (view.getBandGainDb (bandCount == 10 ? 5 : 16) == Catch::Approx (9.0f).margin (0.05f));

        eq.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;

        for (int block = 0; block < 40; ++block)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float sample =
                    0.1f * std::sin (2.0f * 3.14159265f * 1000.0f * static_cast<float> (block * 512 + i) / 48000.0f);
                buffer.setSample (0, i, sample);
                buffer.setSample (1, i, sample);
            }

            eq.processBlock (buffer, midi);
        }

        // +9 dB bei 1 kHz: 0,1 → rund 0,28.
        REQUIRE (buffer.getMagnitude (0, 0, 512) == Catch::Approx (0.282f).margin (0.01f));
    }
}
