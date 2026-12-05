#include "fk/dsp/analysis/TruePeakMeter.h"
#include "fk/dsp/filters/BandSplitter.h"
#include "fk/dsp/nonlinear/Clipper.h"
#include "fk/dsp/nonlinear/HalfbandOversampler.h"
#include "fk/dsp/nonlinear/TubeStage.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;

/// Schickt samples in Blöcken von 64 durch upsample() und downsample(), ohne Bearbeitung.
std::vector<float> roundTrip (fk::dsp::nonlinear::HalfbandOversampler& oversampler, const std::vector<float>& samples)
{
    std::vector<float> output (samples.size());

    for (std::size_t position = 0; position < samples.size(); position += 64)
    {
        const std::size_t count = std::min<std::size_t> (64, samples.size() - position);
        [[maybe_unused]] const auto high = oversampler.upsample ({ samples.data() + position, count });
        oversampler.downsample ({ output.data() + position, count });
    }

    return output;
}
} // namespace

TEST_CASE ("HalfbandOversampler: Laufzeit ist ganzzahlig und stimmt mit der Angabe", "[dsp][oversampler]")
{
    for (const int factor : { 1, 2, 4, 8 })
    {
        fk::dsp::nonlinear::HalfbandOversampler oversampler;
        oversampler.prepare (factor, 64);

        std::vector<float> impulse (512, 0.0f);
        impulse[0] = 1.0f;
        const auto output = roundTrip (oversampler, impulse);

        const auto peakPosition = static_cast<std::size_t> (
            std::ranges::max_element (output, {}, [] (float value) { return std::abs (value); }) - output.begin());
        REQUIRE (peakPosition == oversampler.getLatencySamples());
        // Knapp unter 1: Der Impuls verliert den Anteil oberhalb von 20 kHz.
        REQUIRE (output[peakPosition] == Catch::Approx (1.0f).margin (0.05f));
    }
}

TEST_CASE ("HalfbandOversampler: Hörbereich bleibt unverändert", "[dsp][oversampler]")
{
    for (const int factor : { 2, 4, 8 })
    {
        fk::dsp::nonlinear::HalfbandOversampler oversampler;
        oversampler.prepare (factor, 64);

        for (const double frequency : { 100.0, 1000.0, 10000.0, 18000.0 })
        {
            oversampler.reset();
            const auto input = fk::tests::makeSine (frequency, sampleRate, 9600);
            const auto output = roundTrip (oversampler, input);
            const std::vector<float> settled (output.begin() + 4800, output.end());
            REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (settled, frequency, sampleRate), 1.0f) ==
                     Catch::Approx (0.0f).margin (0.1f));
        }
    }
}

TEST_CASE ("HalfbandOversampler: Obertöne über der halben Abtastrate spiegeln kaum zurück", "[dsp][oversampler]")
{
    // 5 kHz hart begrenzt: Der 7. Oberton (35 kHz) spiegelt ohne Oversampling nach 13 kHz.
    const auto input = fk::tests::makeSine (5000.0, sampleRate, 9600, 4.0f);
    const auto clip = [] (float value) { return std::clamp (value, -1.0f, 1.0f); };

    std::vector<float> plain = input;
    std::ranges::transform (plain, plain.begin(), clip);

    fk::dsp::nonlinear::HalfbandOversampler oversampler;
    oversampler.prepare (8, 64);
    std::vector<float> clean (input.size());

    for (std::size_t position = 0; position < input.size(); position += 64)
    {
        auto high = oversampler.upsample ({ input.data() + position, 64 });
        std::ranges::transform (high, high.begin(), clip);
        oversampler.downsample ({ clean.data() + position, 64 });
    }

    const std::vector<float> plainTail (plain.begin() + 4800, plain.end());
    const std::vector<float> cleanTail (clean.begin() + 4800, clean.end());
    const float aliasPlain = fk::tests::magnitudeAt (plainTail, 13000.0, sampleRate);
    const float aliasClean = fk::tests::magnitudeAt (cleanTail, 13000.0, sampleRate);

    REQUIRE (fk::tests::ratioDb (aliasClean, aliasPlain) < -40.0f);
}

TEST_CASE ("TubeStage: kleines Signal geht mit Verstärkung 1 durch", "[dsp][tube]")
{
    fk::dsp::nonlinear::TubeStage stage;
    stage.prepare (sampleRate);

    auto signal = fk::tests::makeSine (1000.0, sampleRate, 9600, 0.01f);
    stage.process (signal);
    const std::vector<float> settled (signal.begin() + 4800, signal.end());

    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (settled, 1000.0, sampleRate), 0.01f) ==
             Catch::Approx (0.0f).margin (0.2f));
}

TEST_CASE ("TubeStage: zweiter Oberton überwiegt bei mäßigem Pegel, Drive macht mehr Obertöne", "[dsp][tube]")
{
    const auto harmonics = [] (float driveDb)
    {
        fk::dsp::nonlinear::TubeStage stage;
        stage.prepare (sampleRate);
        stage.setDriveDb (driveDb);
        auto signal = fk::tests::makeSine (1000.0, sampleRate, 19200, 0.5f);
        stage.process (signal);
        const std::vector<float> settled (signal.begin() + 9600, signal.end());
        const float first = fk::tests::magnitudeAt (settled, 1000.0, sampleRate);
        return std::array<float, 2> { fk::tests::ratioDb (fk::tests::magnitudeAt (settled, 2000.0, sampleRate), first),
                                      fk::tests::ratioDb (fk::tests::magnitudeAt (settled, 3000.0, sampleRate),
                                                          first) };
    };

    const auto gentle = harmonics (0.0f);
    const auto hot = harmonics (18.0f);

    REQUIRE (gentle[0] > gentle[1]); // zweiter über dem dritten
    REQUIRE (gentle[0] < -20.0f);    // aber noch dezent
    REQUIRE (gentle[0] > -60.0f);    // und vorhanden
    REQUIRE (hot[1] > gentle[1] + 10.0f);
}

TEST_CASE ("TubeStage: begrenzt, bleibt endlich und ohne Gleichanteil", "[dsp][tube]")
{
    fk::dsp::nonlinear::TubeStage stage;
    stage.prepare (sampleRate);
    stage.setDriveDb (30.0f);

    auto signal = fk::tests::makeSine (200.0, sampleRate, 48000, 1.0f);
    stage.process (signal);
    const std::vector<float> settled (signal.begin() + 24000, signal.end());

    double mean = 0.0;
    for (const float sample : settled)
    {
        REQUIRE (std::isfinite (sample));
        mean += sample;
    }

    // Verstärkung wäre 31,6; die Kennlinie hält den Ausgang weit darunter.
    REQUIRE (fk::tests::peak (settled) < 8.0f);
    REQUIRE (std::abs (mean / static_cast<double> (settled.size())) < 0.02);
}

TEST_CASE ("BandSplitter: Summe der Bänder hat überall den Pegel des Eingangs", "[dsp][bandsplitter]")
{
    for (const std::size_t crossoverCount : { std::size_t { 1 }, std::size_t { 2 }, std::size_t { 3 } })
    {
        fk::dsp::filters::BandSplitter splitter;
        splitter.prepare (sampleRate);
        const std::array<float, 3> frequencies { 120.0f, 1000.0f, 6000.0f };
        splitter.setCrossovers ({ frequencies.data(), crossoverCount });
        REQUIRE (splitter.getBandCount() == crossoverCount + 1);

        for (const double frequency : { 50.0, 120.0, 400.0, 1000.0, 2500.0, 6000.0, 12000.0 })
        {
            splitter.reset();
            const auto input = fk::tests::makeSine (frequency, sampleRate, 19200);
            std::vector<float> sum (input.size());

            for (std::size_t i = 0; i < input.size(); ++i)
            {
                const auto bands = splitter.processSample (input[i]);
                sum[i] = bands[0] + bands[1] + bands[2] + bands[3];
            }

            const std::vector<float> settled (sum.begin() + 9600, sum.end());
            REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (settled, frequency, sampleRate), 1.0f) ==
                     Catch::Approx (0.0f).margin (0.05f));
        }
    }
}

TEST_CASE ("BandSplitter: jedes Band enthält seinen Bereich und sperrt die anderen", "[dsp][bandsplitter]")
{
    fk::dsp::filters::BandSplitter splitter;
    splitter.prepare (sampleRate);
    const std::array<float, 3> frequencies { 120.0f, 1000.0f, 6000.0f };
    splitter.setCrossovers (frequencies);

    const std::array<double, 4> centres { 30.0, 350.0, 2500.0, 15000.0 };

    for (std::size_t tone = 0; tone < centres.size(); ++tone)
    {
        splitter.reset();
        const auto input = fk::tests::makeSine (centres[tone], sampleRate, 48000);
        std::array<std::vector<float>, 4> outputs;

        for (const float sample : input)
        {
            const auto bands = splitter.processSample (sample);
            for (std::size_t band = 0; band < 4; ++band)
                outputs[band].push_back (bands[band]);
        }

        for (std::size_t band = 0; band < 4; ++band)
        {
            const std::vector<float> settled (outputs[band].begin() + 24000, outputs[band].end());
            const float level = fk::tests::ratioDb (fk::tests::magnitudeAt (settled, centres[tone], sampleRate), 1.0f);

            if (band == tone)
                REQUIRE (level > -1.5f);
            else
                REQUIRE (level < -12.0f);
        }
    }

    // An der Trennstelle liegen beide Nachbarn bei −6 dB.
    splitter.reset();
    const auto input = fk::tests::makeSine (1000.0, sampleRate, 48000);
    std::vector<float> below;
    std::vector<float> above;

    for (const float sample : input)
    {
        const auto bands = splitter.processSample (sample);
        below.push_back (bands[1]);
        above.push_back (bands[2]);
    }

    const std::vector<float> belowTail (below.begin() + 24000, below.end());
    const std::vector<float> aboveTail (above.begin() + 24000, above.end());
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (belowTail, 1000.0, sampleRate), 1.0f) ==
             Catch::Approx (-6.0f).margin (0.3f));
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (aboveTail, 1000.0, sampleRate), 1.0f) ==
             Catch::Approx (-6.0f).margin (0.3f));
}

TEST_CASE ("TruePeakMeter: findet die Spitze zwischen den Samples", "[dsp][truepeak]")
{
    // Sinus bei fs/4, um 45° versetzt: jedes Sample ist ±0,707, die Welle erreicht 1,0.
    std::vector<float> signal (4800);
    for (std::size_t i = 0; i < signal.size(); ++i)
        signal[i] =
            static_cast<float> (std::sin (std::numbers::pi * 0.5 * static_cast<double> (i) + std::numbers::pi * 0.25));

    REQUIRE (fk::tests::peak (signal) == Catch::Approx (0.7071f).margin (0.001f));

    fk::dsp::analysis::TruePeakMeter meter;
    REQUIRE (fk::tests::ratioDb (meter.process (signal), 1.0f) == Catch::Approx (0.0f).margin (0.3f));
}

TEST_CASE ("TruePeakMeter: tiefer Ton und Stille stimmen mit dem Abtastwert überein", "[dsp][truepeak]")
{
    fk::dsp::analysis::TruePeakMeter meter;
    const auto sine = fk::tests::makeSine (100.0, sampleRate, 4800, 0.5f);
    REQUIRE (meter.process (sine) == Catch::Approx (0.5f).margin (0.005f));

    meter.reset();
    const std::vector<float> silence (480, 0.0f);
    REQUIRE (meter.process (silence) == 0.0f);
}

TEST_CASE ("Clipper: unter dem Knie unverändert, nie über der Grenze, stetig am Knie", "[dsp][clipper]")
{
    fk::dsp::nonlinear::Clipper clipper;
    clipper.setCeilingDb (-6.0f);
    const float ceiling = std::pow (10.0f, -6.0f / 20.0f);

    clipper.setSoftness (0.0f);
    REQUIRE (clipper.processSample (0.3f) == 0.3f);
    REQUIRE (clipper.processSample (0.9f) == Catch::Approx (ceiling));
    REQUIRE (clipper.processSample (-0.9f) == Catch::Approx (-ceiling));

    clipper.setSoftness (0.5f);
    REQUIRE (clipper.processSample (0.2f) == 0.2f); // Knie bei der halben Grenze (0,25)
    REQUIRE (clipper.processSample (0.26f) == Catch::Approx (0.26f).margin (0.001f));

    float previous = 0.0f;
    for (float input = 0.0f; input < 4.0f; input += 0.001f)
    {
        const float output = clipper.processSample (input);
        REQUIRE (output <= ceiling);
        REQUIRE (output >= previous);          // steigt monoton
        REQUIRE (output - previous < 0.0011f); // kein Sprung, Steigung höchstens 1
        previous = output;
    }
}
