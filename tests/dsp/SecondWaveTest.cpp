#include "fk/dsp/analysis/LoudnessMeter.h"
#include "fk/dsp/analysis/PitchTracker.h"
#include "fk/dsp/dynamics/DeEsser.h"
#include "fk/dsp/dynamics/TransientShaper.h"
#include "fk/dsp/nonlinear/TapeSaturation.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <numbers>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;

std::vector<float> mixOf (const std::vector<float>& a, const std::vector<float>& b)
{
    std::vector<float> sum (a.size());

    for (std::size_t i = 0; i < a.size(); ++i)
        sum[i] = a[i] + b[i];

    return sum;
}

std::vector<float> tailOf (const std::vector<float>& samples)
{
    return { samples.begin() + static_cast<std::ptrdiff_t> (samples.size() / 2), samples.end() };
}
} // namespace

TEST_CASE ("DeEsser: senkt nur laute Höhen, lässt Tiefen stehen, Listen zeigt den oberen Teil", "[dsp][secondwave]")
{
    const auto low = fk::tests::makeSine (300.0, sampleRate, 48000, 0.3f);
    const auto loudHigh = fk::tests::makeSine (12000.0, sampleRate, 48000, 0.3f);
    const auto quietHigh = fk::tests::makeSine (12000.0, sampleRate, 48000, 0.005f);

    fk::dsp::dynamics::DeEsser deEsser;
    deEsser.prepare (sampleRate);
    deEsser.setFrequencyHz (4000.0f); // der hohe Ton liegt weit über der Trennung: fast ganz im oberen Teil
    deEsser.setThresholdDb (-30.0f);
    deEsser.setRangeDb (12.0f);

    auto left = mixOf (low, loudHigh);
    auto right = left;
    deEsser.process (left, right);
    REQUIRE (deEsser.getCurrentGainReductionDb() == Catch::Approx (-12.0f).margin (0.1f)); // an Range begrenzt
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tailOf (left), 12000.0, sampleRate), 0.3f) ==
             Catch::Approx (-12.0f).margin (0.5f));
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tailOf (left), 300.0, sampleRate), 0.3f) ==
             Catch::Approx (0.0f).margin (0.2f));

    // Leise Höhen (−46 dB) bleiben unberührt.
    deEsser.reset();
    left = mixOf (low, quietHigh);
    right = left;
    deEsser.process (left, right);
    REQUIRE (deEsser.getCurrentGainReductionDb() == 0.0f);
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tailOf (left), 12000.0, sampleRate), 0.005f) ==
             Catch::Approx (0.0f).margin (0.3f));

    // Listen: der tiefe Ton fehlt.
    deEsser.setListen (true);
    deEsser.reset();
    left = mixOf (low, quietHigh);
    right = left;
    deEsser.process (left, right);
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tailOf (left), 300.0, sampleRate), 0.3f) < -40.0f);
}

TEST_CASE ("TransientShaper: Attack hebt den Anschlag, Sustain den Ausklang, Dauerton bleibt", "[dsp][secondwave]")
{
    // Schläge im Halbsekundenabstand: 200-Hz-Ton, der in 150 ms um 40 dB abklingt.
    std::vector<float> drum (96000);

    for (std::size_t i = 0; i < drum.size(); ++i)
    {
        const double t = static_cast<double> (i % 24000) / sampleRate;
        drum[i] = static_cast<float> (0.5 * std::exp (-t * 30.0) * std::sin (2.0 * std::numbers::pi * 200.0 * t));
    }

    // Pegel im Anschlag (erste 10 ms) und im Ausklang (60 bis 120 ms) des dritten Schlags.
    const auto measure = [&drum] (float attack, float sustain)
    {
        fk::dsp::dynamics::TransientShaper shaper;
        shaper.prepare (sampleRate);
        shaper.setAttack (attack);
        shaper.setSustain (sustain);
        auto left = drum;
        auto right = drum;
        shaper.process (left, right);
        const auto block = [&left] (std::size_t from, std::size_t to)
        {
            return fk::tests::rms (std::vector<float> (left.begin() + static_cast<std::ptrdiff_t> (48000 + from),
                                                       left.begin() + static_cast<std::ptrdiff_t> (48000 + to)));
        };
        return std::pair { block (0, 480), block (2880, 5760) };
    };

    const auto [dryHit, dryTail] = measure (0.0f, 0.0f);
    const auto [punchHit, punchTail] = measure (1.0f, 0.0f);
    const auto [softHit, softTail] = measure (-1.0f, 0.0f);
    const auto [roomHit, roomTail] = measure (0.0f, 1.0f);
    const auto [dryHitAgain, shortTail] = measure (0.0f, -1.0f);

    REQUIRE (fk::tests::ratioDb (punchHit, dryHit) > 3.0f);
    REQUIRE (std::abs (fk::tests::ratioDb (punchTail, dryTail)) < 1.5f);
    REQUIRE (fk::tests::ratioDb (softHit, dryHit) < -3.0f);
    REQUIRE (fk::tests::ratioDb (roomTail, dryTail) > 3.0f);
    REQUIRE (fk::tests::ratioDb (shortTail, dryTail) < -3.0f);
    REQUIRE (std::abs (fk::tests::ratioDb (roomHit, dryHit)) < 2.0f);
    REQUIRE (dryHitAgain == Catch::Approx (dryHit).epsilon (0.2));

    // Dauerton: nach dem Einschwingen keine Regelung.
    fk::dsp::dynamics::TransientShaper shaper;
    shaper.prepare (sampleRate);
    shaper.setAttack (1.0f);
    shaper.setSustain (1.0f);
    auto left = fk::tests::makeSine (500.0, sampleRate, 96000, 0.5f);
    auto right = left;
    shaper.process (left, right);
    REQUIRE (std::abs (shaper.getCurrentGainDb()) < 1.0f);
}

TEST_CASE ("TapeSaturation: verrundet Spitzen, Drive und Bias machen Obertöne, Mix 0 ist das Original",
           "[dsp][secondwave]")
{
    const auto harmonics = [] (float driveDb, float bias)
    {
        fk::dsp::nonlinear::TapeSaturation tape;
        tape.prepare (sampleRate, 256);
        tape.setDriveDb (driveDb);
        tape.setBias (bias);
        tape.setBumpDb (0.0f);
        tape.setToneHz (20000.0f);
        auto left = fk::tests::makeSine (1000.0, sampleRate, 48000, 0.5f);
        auto right = left;
        tape.process (left, right);
        const auto tail = tailOf (left);
        const float first = fk::tests::magnitudeAt (tail, 1000.0, sampleRate);
        return std::array<float, 3> { fk::tests::ratioDb (fk::tests::magnitudeAt (tail, 2000.0, sampleRate), first),
                                      fk::tests::ratioDb (fk::tests::magnitudeAt (tail, 3000.0, sampleRate), first),
                                      fk::tests::peak (tail) };
    };

    const auto gentle = harmonics (0.0f, 0.0f);
    const auto hot = harmonics (18.0f, 0.0f);
    const auto biased = harmonics (6.0f, 1.0f);

    REQUIRE (hot[1] > gentle[1] + 10.0f); // mehr dritter Oberton mit Drive
    REQUIRE (gentle[0] < -60.0f);         // symmetrisch: kein zweiter Oberton
    REQUIRE (biased[0] > -40.0f);         // Bias bringt den zweiten
    REQUIRE (hot[2] < 0.5f);              // +18 dB Drive: die Spitze bleibt unter dem Eingang (Pegelausgleich)

    // Head Bump hebt 80 Hz an.
    fk::dsp::nonlinear::TapeSaturation tape;
    tape.prepare (sampleRate, 256);
    tape.setBumpDb (4.0f);
    REQUIRE (tape.getLatencySamples() == 41);
    auto low = fk::tests::makeSine (80.0, sampleRate, 48000, 0.05f);
    auto lowRight = low;
    tape.process (low, lowRight);
    REQUIRE (fk::tests::ratioDb (fk::tests::magnitudeAt (tailOf (low), 80.0, sampleRate), 0.05f) ==
             Catch::Approx (4.0f).margin (0.5f));

    // Mix 0: das Original, um die Latenz verzögert.
    tape.setMix (0.0f);
    tape.reset();
    const auto input = fk::tests::makeSine (440.0, sampleRate, 4800, 0.5f);
    auto left = input;
    auto right = input;
    tape.process (left, right);

    for (std::size_t i = 41; i < input.size(); ++i)
        REQUIRE (left[i] == input[i - 41]);
}

TEST_CASE ("PitchTracker: findet die Tonhöhe auf wenige Cent, auch bei schwachem Grundton", "[dsp][secondwave]")
{
    const auto cents = [] (float measured, double expected)
    { return 1200.0 * std::log2 (static_cast<double> (measured) / expected); };

    for (const double frequency : { 41.2, 82.41, 110.0, 196.0, 329.63, 440.0, 987.77 })
    {
        fk::dsp::analysis::PitchTracker tracker;
        tracker.prepare (sampleRate);
        tracker.process (fk::tests::makeSine (frequency, sampleRate, 24000, 0.3f));
        INFO ("Sinus " << frequency << " Hz, gemessen " << tracker.getFrequencyHz());
        REQUIRE (tracker.getFrequencyHz() > 0.0f);
        REQUIRE (std::abs (cents (tracker.getFrequencyHz(), frequency)) < 5.0);
        REQUIRE (tracker.getClarity() > 0.9f);
    }

    // Saite mit starken Obertönen und schwachem Grundton (tiefes E einer Bassgitarre).
    std::vector<float> string (24000);

    for (std::size_t i = 0; i < string.size(); ++i)
    {
        const double phase = 2.0 * std::numbers::pi * 41.2 * static_cast<double> (i) / sampleRate;
        string[i] = static_cast<float> (0.05 * std::sin (phase) + 0.3 * std::sin (2.0 * phase) +
                                        0.2 * std::sin (3.0 * phase) + 0.1 * std::sin (4.0 * phase));
    }

    fk::dsp::analysis::PitchTracker tracker;
    tracker.prepare (sampleRate);
    tracker.process (string);
    REQUIRE (std::abs (cents (tracker.getFrequencyHz(), 41.2)) < 8.0);

    // Stille: kein Ton.
    tracker.process (std::vector<float> (24000, 0.0f));
    REQUIRE (tracker.getFrequencyHz() == 0.0f);
}

TEST_CASE ("LoudnessMeter: −23 LUFS für den Normton, Gating übergeht leise Stellen, True Peak", "[dsp][secondwave]")
{
    // Normton nach EBU: 997 Hz in beiden Kanälen mit −23 dBFS ergibt −23,0 LUFS.
    const float amplitude = std::pow (10.0f, -23.0f / 20.0f);
    const auto tone = fk::tests::makeSine (997.0, sampleRate, 480000, amplitude);

    fk::dsp::analysis::LoudnessMeter meter;
    meter.prepare (sampleRate);
    REQUIRE (meter.getIntegratedLufs() == fk::dsp::analysis::LoudnessMeter::silenceLufs);
    meter.process (tone, tone);

    REQUIRE (meter.getMomentaryLufs() == Catch::Approx (-23.0f).margin (0.1f));
    REQUIRE (meter.getShortTermLufs() == Catch::Approx (-23.0f).margin (0.1f));
    REQUIRE (meter.getIntegratedLufs() == Catch::Approx (-23.0f).margin (0.1f));
    REQUIRE (meter.getTruePeakDb() == Catch::Approx (-23.0f).margin (0.2f));

    // Danach zehn Sekunden 40 dB leiser: Momentary fällt, Integrated bleibt (relatives Gate).
    const auto quiet = fk::tests::makeSine (997.0, sampleRate, 480000, amplitude * 0.01f);
    meter.process (quiet, quiet);
    REQUIRE (meter.getMomentaryLufs() == Catch::Approx (-63.0f).margin (0.2f));
    REQUIRE (meter.getIntegratedLufs() == Catch::Approx (-23.0f).margin (0.2f));

    // Ein tiefer Ton gleichen Pegels zählt weniger (K-Bewertung).
    meter.reset();
    const auto bass = fk::tests::makeSine (40.0, sampleRate, 240000, amplitude);
    meter.process (bass, bass);
    REQUIRE (meter.getIntegratedLufs() < -26.0f);

    // Bei 44,1 kHz stimmt der Normton ebenfalls.
    fk::dsp::analysis::LoudnessMeter other;
    other.prepare (44100.0);
    const auto tone441 = fk::tests::makeSine (997.0, 44100.0, 220500, amplitude);
    other.process (tone441, tone441);
    REQUIRE (other.getIntegratedLufs() == Catch::Approx (-23.0f).margin (0.1f));
}
