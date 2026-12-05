#include "fk/dsp/dynamics/MassStage.h"
#include "fk/dsp/dynamics/MultibandCompressor.h"
#include "fk/dsp/dynamics/TubeCompressor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <numbers>
#include <span>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;

double rmsOf (const std::vector<float>& samples, std::size_t from, std::size_t to)
{
    double sum = 0.0;

    for (std::size_t i = from; i < to; ++i)
        sum += static_cast<double> (samples[i]) * samples[i];

    return std::sqrt (sum / static_cast<double> (to - from));
}
} // namespace

TEST_CASE ("MassStage: bei null bitgleich, hebt den Ausklang an, lässt die Spitze stehen", "[dsp][mass]")
{
    constexpr std::size_t length = 96000;

    // Zwei Töne (110 Hz und 3 kHz), die nach einem Anschlag in einer halben Sekunde um 40 dB abklingen, zweimal.
    std::vector<float> dryLeft (length);
    std::vector<float> dryRight (length);

    for (std::size_t i = 0; i < length; ++i)
    {
        const double t = static_cast<double> (i % 48000) / sampleRate;
        const double envelope = std::exp (-t * 9.2);
        const double low = std::sin (2.0 * std::numbers::pi * 110.0 * static_cast<double> (i) / sampleRate);
        const double high = 0.3 * std::sin (2.0 * std::numbers::pi * 3000.0 * static_cast<double> (i) / sampleRate);
        dryLeft[i] = static_cast<float> (0.5 * envelope * (low + high));
        dryRight[i] = static_cast<float> (0.5 * envelope * (0.6 * low + high));
    }

    const auto run = [&] (float amount, std::vector<float>& left, std::vector<float>& right)
    {
        fk::dsp::dynamics::MassStage mass;
        mass.prepare (sampleRate);
        mass.setAmount (amount);
        mass.reset();
        left = dryLeft;
        right = dryRight;
        float largest = 0.0f;

        for (std::size_t at = 0; at < length; at += 32)
        {
            mass.process (std::span<float> (left).subspan (at, 32), std::span<float> (right).subspan (at, 32));
            largest = std::max (largest, mass.getBoostDb());
        }

        return largest;
    };

    std::vector<float> left;
    std::vector<float> right;
    run (0.0f, left, right);
    CHECK (left == dryLeft);
    CHECK (right == dryRight);

    const float boost = run (1.0f, left, right);
    CHECK (boost > 3.0f);

    // Ausklang des zweiten Anschlags (0,25 bis 0,45 s danach): deutlich lauter als trocken.
    const std::size_t from = 48000 + 12000;
    const std::size_t to = 48000 + 21600;
    const double tailGain = 20.0 * std::log10 (rmsOf (left, from, to) / rmsOf (dryLeft, from, to));
    CHECK (tailGain > 6.0);
    CHECK (tailGain < 20.0);
    CHECK (fk::tests::peak (left) < fk::tests::peak (dryLeft) * 1.25f); // die Spitze wächst kaum

    std::vector<float> halfLeft;
    std::vector<float> halfRight;
    run (0.5f, halfLeft, halfRight);
    const double halfGain = 20.0 * std::log10 (rmsOf (halfLeft, from, to) / rmsOf (dryLeft, from, to));
    CHECK (halfGain > 2.0);
    CHECK (halfGain < tailGain);
}

TEST_CASE ("TubeCompressor: regelt nach Kennlinie, Latenz stimmt, leise bleibt unverändert", "[dsp][tubecomp]")
{
    fk::dsp::dynamics::TubeCompressor compressor;
    compressor.prepare (sampleRate, 256);
    compressor.setThresholdDb (-20.0f);
    compressor.setRatio (4.0f);
    compressor.setAttackMs (10.0);
    compressor.setReleaseMs (100.0);
    compressor.setDriveDb (0.0f);
    REQUIRE (compressor.getLatencySamples() == 35);

    // Laut: Sinus mit Spitze 0,5 (−6 dB). 14 dB über dem Threshold, außerhalb des Knies: 10,5 dB Absenkung.
    auto left = fk::tests::makeSine (1000.0, sampleRate, 48000, 0.5f);
    auto right = left;
    compressor.process (left, right);
    REQUIRE (compressor.getCurrentGainReductionDb() == Catch::Approx (-10.5f).margin (0.5f));

    const std::vector<float> tail (left.begin() + 24000, left.end());
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tail, 1000.0, sampleRate), 0.5f) ==
             Catch::Approx (-10.5f).margin (0.7f));

    // Leise (−46 dB): keine Regelung, Pegel unverändert, nur um die Latenz verzögert.
    compressor.reset();
    auto quiet = fk::tests::makeSine (1000.0, sampleRate, 24000, 0.005f);
    auto quietRight = quiet;
    compressor.process (quiet, quietRight);
    const std::vector<float> quietTail (quiet.begin() + 12000, quiet.end());
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (quietTail, 1000.0, sampleRate), 0.005f) ==
             Catch::Approx (0.0f).margin (0.2f));
}

TEST_CASE ("TubeCompressor: Drive färbt, ohne den Pegel leiser Signale zu ändern; Mix 0 ist das Original",
           "[dsp][tubecomp]")
{
    const auto run = [] (float driveDb, float amplitude)
    {
        fk::dsp::dynamics::TubeCompressor compressor;
        compressor.prepare (sampleRate, 256);
        compressor.setThresholdDb (0.0f); // Regelung praktisch aus: nur die Röhre
        compressor.setRatio (1.5f);
        compressor.setDriveDb (driveDb);
        auto left = fk::tests::makeSine (1000.0, sampleRate, 24000, amplitude);
        auto right = left;
        compressor.process (left, right);
        return std::vector<float> (left.begin() + 12000, left.end());
    };

    const auto clean = run (0.0f, 0.25f);
    const auto driven = run (18.0f, 0.25f);
    const auto harmonic = [] (const std::vector<float>& signal)
    {
        return fk::tests::ratioDb (fk::tests::magnitudeAt (signal, 2000.0, sampleRate),
                                   fk::tests::magnitudeAt (signal, 1000.0, sampleRate));
    };

    REQUIRE (harmonic (driven) > harmonic (clean) + 10.0f);

    // Sehr leise: 18 dB Drive ändern den Pegel nicht.
    const auto quiet = run (18.0f, 0.002f);
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (quiet, 1000.0, sampleRate), 0.002f) ==
             Catch::Approx (0.0f).margin (0.3f));

    // Mix 0: das Eingangssignal, um die Latenz verzögert.
    fk::dsp::dynamics::TubeCompressor compressor;
    compressor.prepare (sampleRate, 256);
    compressor.setThresholdDb (-30.0f);
    compressor.setDriveDb (12.0f);
    compressor.setMix (0.0f);
    const auto input = fk::tests::makeSine (440.0, sampleRate, 4800, 0.5f);
    auto left = input;
    auto right = input;
    compressor.process (left, right);

    for (std::size_t i = 35; i < input.size(); ++i)
        REQUIRE (left[i] == input[i - 35]);
}

TEST_CASE ("MultibandCompressor: untätig ist die Summe das Original im Pegel", "[dsp][multiband]")
{
    fk::dsp::dynamics::MultibandCompressor compressor;
    compressor.prepare (sampleRate);

    for (std::size_t band = 0; band < 4; ++band)
        compressor.setBand (band, { .thresholdDb = 0.0f, .ratio = 1.0f });

    for (const double frequency : { 60.0, 500.0, 3000.0, 12000.0 })
    {
        compressor.reset();
        auto left = fk::tests::makeSine (frequency, sampleRate, 19200, 0.5f);
        auto right = left;
        compressor.process (left, right);
        const std::vector<float> tail (left.begin() + 9600, left.end());
        REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tail, frequency, sampleRate), 0.5f) ==
                 Catch::Approx (0.0f).margin (0.1f));
    }
}

TEST_CASE ("MultibandCompressor: ein lauter Bass drückt nur sein Band, Solo lässt nur eines durch", "[dsp][multiband]")
{
    fk::dsp::dynamics::MultibandCompressor compressor;
    compressor.prepare (sampleRate);

    for (std::size_t band = 0; band < 4; ++band)
        compressor.setBand (band, { .thresholdDb = -30.0f, .ratio = 8.0f, .attackMs = 5.0, .releaseMs = 50.0 });

    // Lauter Bass (60 Hz, −6 dB) und leise Höhen (10 kHz, −40 dB).
    const auto bass = fk::tests::makeSine (60.0, sampleRate, 48000, 0.5f);
    const auto treble = fk::tests::makeSine (10000.0, sampleRate, 48000, 0.01f);
    std::vector<float> left (bass.size());

    for (std::size_t i = 0; i < left.size(); ++i)
        left[i] = bass[i] + treble[i];

    auto right = left;
    compressor.process (left, right);
    const std::vector<float> tail (left.begin() + 24000, left.end());

    REQUIRE (compressor.getBandReductionDb (0) < -15.0f);
    REQUIRE (compressor.getBandReductionDb (3) == Catch::Approx (0.0f).margin (0.1f));
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tail, 60.0, sampleRate), 0.5f) < -15.0f);
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tail, 10000.0, sampleRate), 0.01f) ==
             Catch::Approx (0.0f).margin (0.3f));

    // Solo auf dem obersten Band: Der Bass verschwindet.
    compressor.setBand (3, { .thresholdDb = -30.0f, .ratio = 8.0f, .solo = true });
    compressor.reset();

    for (std::size_t i = 0; i < left.size(); ++i)
        left[i] = right[i] = bass[i] + treble[i];

    compressor.process (left, right);
    const std::vector<float> soloTail (left.begin() + 24000, left.end());
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (soloTail, 60.0, sampleRate), 0.5f) < -60.0f);
    REQUIRE (fk::tests::magnitudeAt (soloTail, 10000.0, sampleRate) > 0.008f);
}
