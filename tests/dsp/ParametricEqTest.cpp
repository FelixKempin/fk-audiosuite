#include "fk/dsp/filters/ParametricEq.h"

#include "fk/dsp/filters/GraphicEq.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;
using fk::dsp::filters::ParametricEq;

/// Gemessene Verstärkung in dB für einen Sinus, links und rechts gleich.
float measuredGainDb (ParametricEq& eq, double frequency)
{
    eq.reset();
    auto left = fk::tests::makeSine (frequency, sampleRate, 48000, 0.25f);
    auto right = left;
    eq.process (left, right);
    const std::vector<float> tail (left.begin() + 24000, left.end());
    return fk::tests::ratioDb (fk::tests::magnitudeAt (tail, frequency, sampleRate), 0.25f);
}
} // namespace

TEST_CASE ("ParametricEq: neutral bitgleich", "[dsp][eq]")
{
    ParametricEq eq;
    eq.prepare (sampleRate);
    const auto original = fk::tests::makeSine (440.0, sampleRate, 4800, 0.5f);
    auto left = original;
    auto right = original;
    eq.process (left, right);
    REQUIRE (left == original);
    REQUIRE (right == original);
}

TEST_CASE ("ParametricEq: Bandtypen wirken wie berechnet", "[dsp][eq]")
{
    ParametricEq eq;
    eq.prepare (sampleRate);
    ParametricEq::Settings settings;
    settings.bands[0] = { .type = ParametricEq::BandType::bell, .frequencyHz = 1000.0f, .gainDb = 6.0f, .q = 1.0f };
    settings.bands[1] = { .type = ParametricEq::BandType::lowShelf, .frequencyHz = 100.0f, .gainDb = -9.0f };
    settings.bands[2] = { .type = ParametricEq::BandType::notch, .frequencyHz = 5000.0f, .q = 4.0f };
    eq.setSettings (settings);

    REQUIRE (measuredGainDb (eq, 1000.0) == Catch::Approx (6.0f).margin (0.2f));
    REQUIRE (measuredGainDb (eq, 25.0) == Catch::Approx (-9.0f).margin (0.5f));
    REQUIRE (measuredGainDb (eq, 5000.0) < -40.0f);

    // Die Kurve für die Oberfläche stimmt mit der Messung überein.
    for (const double frequency : { 60.0, 300.0, 1000.0, 3000.0, 12000.0 })
        REQUIRE (ParametricEq::magnitudeDb (settings, frequency, sampleRate) ==
                 Catch::Approx (static_cast<double> (measuredGainDb (eq, frequency))).margin (0.15));

    // Ausgeschaltetes Band wirkt nicht.
    settings.bands[0].enabled = false;
    eq.setSettings (settings);
    REQUIRE (measuredGainDb (eq, 1000.0) == Catch::Approx (0.0f).margin (0.3f));
}

TEST_CASE ("ParametricEq: Flankensteilheit von Hoch- und Tiefpass", "[dsp][eq]")
{
    for (const int slope : { 12, 24, 48 })
    {
        ParametricEq eq;
        eq.prepare (sampleRate);
        ParametricEq::Settings settings;
        settings.highPass = { .enabled = true, .frequencyHz = 400.0f, .slopeDb = slope };
        settings.lowPass = { .enabled = true, .frequencyHz = 2000.0f, .slopeDb = slope };
        eq.setSettings (settings);

        // Eine Oktave jenseits der Eckfrequenz: ungefähr die Steilheit, an der Eckfrequenz −3 dB.
        REQUIRE (measuredGainDb (eq, 200.0) == Catch::Approx (static_cast<float> (-slope)).margin (1.0f));
        REQUIRE (measuredGainDb (eq, 4000.0) == Catch::Approx (static_cast<float> (-slope)).margin (1.5f));
        REQUIRE (measuredGainDb (eq, 400.0) == Catch::Approx (-3.0f).margin (0.3f));
        REQUIRE (measuredGainDb (eq, 894.0) == Catch::Approx (0.0f).margin (0.8f));
    }
}

TEST_CASE ("ParametricEq: Band auf Mitte oder Seite lässt den anderen Teil unberührt", "[dsp][eq]")
{
    const auto input = fk::tests::makeSine (1000.0, sampleRate, 48000, 0.25f);

    const auto run = [&input] (ParametricEq::Placement placement, bool sideSignal)
    {
        ParametricEq eq;
        eq.prepare (sampleRate);
        ParametricEq::Settings settings;
        settings.bands[0] = { .placement = placement, .frequencyHz = 1000.0f, .gainDb = -12.0f, .q = 1.0f };
        eq.setSettings (settings);

        // Mittensignal: links = rechts. Seitensignal: links = −rechts.
        auto left = input;
        auto right = input;

        if (sideSignal)
            for (float& sample : right)
                sample = -sample;

        eq.process (left, right);
        const std::vector<float> tail (left.begin() + 24000, left.end());
        return fk::tests::ratioDb (fk::tests::magnitudeAt (tail, 1000.0, sampleRate), 0.25f);
    };

    REQUIRE (run (ParametricEq::Placement::mid, false) == Catch::Approx (-12.0f).margin (0.2f));
    REQUIRE (run (ParametricEq::Placement::mid, true) == Catch::Approx (0.0f).margin (0.05f));
    REQUIRE (run (ParametricEq::Placement::side, true) == Catch::Approx (-12.0f).margin (0.2f));
    REQUIRE (run (ParametricEq::Placement::side, false) == Catch::Approx (0.0f).margin (0.05f));
}

TEST_CASE ("GraphicEq: Mitte ist bitgleich, ein Schieber wirkt an seiner Frequenz", "[dsp][eq]")
{
    using fk::dsp::filters::GraphicEq;

    for (const std::size_t bandCount : { std::size_t { 10 }, std::size_t { 30 } })
    {
        GraphicEq eq;
        eq.prepare (sampleRate, bandCount);
        const auto original = fk::tests::makeSine (440.0, sampleRate, 4800, 0.5f);
        auto left = original;
        auto right = original;
        eq.process (left, right);
        REQUIRE (left == original);

        // Das Band bei 1 kHz um 6 dB anheben.
        const std::size_t band = bandCount == 10 ? 5 : 16;
        REQUIRE (GraphicEq::centreFrequency (bandCount, band) == 1000.0f);
        eq.setGainDb (band, 6.0f);

        auto tone = fk::tests::makeSine (1000.0, sampleRate, 48000, 0.25f);
        auto toneRight = tone;
        eq.process (tone, toneRight);
        const std::vector<float> tail (tone.begin() + 24000, tone.end());
        REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tail, 1000.0, sampleRate), 0.25f) ==
                 Catch::Approx (6.0f).margin (0.2f));
        REQUIRE (eq.magnitudeDb (1000.0) == Catch::Approx (6.0).margin (0.1));

        // Zwei Oktaven daneben bleibt fast nichts; bei Terzbändern noch weniger.
        REQUIRE (std::abs (eq.magnitudeDb (250.0)) < (bandCount == 10 ? 1.0 : 0.2));
    }

    // Bei 44,1 kHz liegt das 20-kHz-Band unter der halben Abtastrate und rechnet stabil.
    GraphicEq eq;
    eq.prepare (44100.0, 30);
    eq.setGainDb (29, 12.0f);
    auto noise = fk::tests::makeSine (15000.0, 44100.0, 4410, 0.1f);
    auto noiseRight = noise;
    eq.process (noise, noiseRight);
    REQUIRE (std::isfinite (fk::tests::peak (noise)));
    REQUIRE (fk::tests::peak (noise) < 1.0f);
}
