#include "fk/dsp/analysis/PitchTracker.h"
#include "fk/dsp/dynamics/Expander.h"
#include "fk/dsp/filters/DynamicEq.h"
#include "fk/dsp/generators/SignalGenerator.h"
#include "fk/dsp/modulation/RotarySpeaker.h"
#include "fk/dsp/pitch/PitchShifter.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;

std::vector<float> tailOf (const std::vector<float>& samples)
{
    return { samples.begin() + static_cast<std::ptrdiff_t> (samples.size() / 2), samples.end() };
}
} // namespace

TEST_CASE ("Expander: Kennlinie, Range begrenzt, Lautes bleibt", "[dsp][thirdwave]")
{
    fk::dsp::dynamics::Expander expander;
    expander.prepare (sampleRate);
    expander.setThresholdDb (-30.0f);
    expander.setRatio (3.0f);
    expander.setRangeDb (30.0f);
    expander.setAttackMs (1.0);
    expander.setReleaseMs (50.0);

    REQUIRE (expander.computeGainReductionDb (-20.0f) == 0.0f);
    REQUIRE (expander.computeGainReductionDb (-40.0f) == Catch::Approx (-20.0f)); // 10 dB darunter, Ratio 3: 20 dB weg
    REQUIRE (expander.computeGainReductionDb (-80.0f) == Catch::Approx (-30.0f)); // Range

    auto loud = fk::tests::makeSine (500.0, sampleRate, 24000, 0.5f);
    auto loudRight = loud;
    expander.process (loud, loudRight);
    REQUIRE (fk::tests::peak (tailOf (loud)) == Catch::Approx (0.5f).margin (0.01f));

    // −40 dB: 20 dB Absenkung (der Spitzenwertdetektor schwankt mit dem Ton, deshalb grob).
    auto quiet = fk::tests::makeSine (500.0, sampleRate, 48000, 0.01f);
    auto quietRight = quiet;
    expander.process (quiet, quietRight);
    REQUIRE (fk::tests::ratioDb (fk::tests::peak (tailOf (quiet)), 0.01f) == Catch::Approx (-20.0f).margin (3.0f));
    REQUIRE (expander.getCurrentGainReductionDb() < -15.0f);
}

TEST_CASE ("DynamicEq: senkt ein Band nur bei lautem Signal, fester Gain wirkt immer", "[dsp][thirdwave]")
{
    using fk::dsp::filters::DynamicEq;

    const auto gainAt = [] (float amplitude, const DynamicEq::Band& band)
    {
        DynamicEq eq;
        eq.prepare (sampleRate);
        eq.setBand (0, band);
        auto left = fk::tests::makeSine (1000.0, sampleRate, 48000, amplitude);
        auto right = left;
        eq.process (left, right);
        return fk::tests::ratioDb (fk::tests::magnitudeAt (tailOf (left), 1000.0, sampleRate), amplitude);
    };

    const DynamicEq::Band dynamic { .frequencyHz = 1000.0f, .q = 2.0f, .thresholdDb = -30.0f, .rangeDb = -9.0f };

    // Leise (−46 dB): unter dem Threshold, unverändert. Laut (−6 dB): 24 dB darüber, volle Range.
    REQUIRE (gainAt (0.005f, dynamic) == Catch::Approx (0.0f).margin (0.2f));
    REQUIRE (gainAt (0.5f, dynamic) == Catch::Approx (-9.0f).margin (1.0f));

    // Fester Gain ohne Dynamik: wie ein normaler EQ.
    REQUIRE (gainAt (0.005f, { .frequencyHz = 1000.0f, .q = 2.0f, .gainDb = 6.0f }) ==
             Catch::Approx (6.0f).margin (0.2f));

    // Neutral: bitgleich im Pegel.
    REQUIRE (gainAt (0.5f, { .frequencyHz = 1000.0f }) == Catch::Approx (0.0f).margin (0.01f));
}

TEST_CASE ("RotarySpeaker: Drehzahlen, Horn beschleunigt schneller, Stereo und Schwebung", "[dsp][thirdwave]")
{
    using fk::dsp::modulation::RotarySpeaker;
    RotarySpeaker rotary;
    rotary.setSpeed (RotarySpeaker::Speed::slow);
    rotary.prepare (sampleRate);
    REQUIRE (rotary.getHornRateHz() == Catch::Approx (0.8f));

    // Auf schnell schalten: nach einer Sekunde ist das Horn weit, die Trommel noch nicht.
    rotary.setSpeed (RotarySpeaker::Speed::fast);
    auto left = fk::tests::makeSine (2000.0, sampleRate, 48000, 0.3f);
    auto right = left;
    rotary.process (left, right);
    REQUIRE (rotary.getHornRateHz() > 4.5f);
    REQUIRE (rotary.getDrumRateHz() < 3.0f);

    // Weiterlaufen bis zur vollen Drehzahl: der Pegel schwankt, links und rechts versetzt.
    for (int i = 0; i < 12; ++i)
    {
        left = fk::tests::makeSine (2000.0, sampleRate, 48000, 0.3f);
        right = left;
        rotary.process (left, right);
    }

    REQUIRE (rotary.getHornRateHz() == Catch::Approx (6.7f).margin (0.05f));
    REQUIRE (rotary.getDrumRateHz() == Catch::Approx (5.7f).margin (0.2f));
    REQUIRE (left != right);

    float lowest = 10.0f;
    float highest = 0.0f;

    for (std::size_t start = 0; start + 480 <= left.size(); start += 480)
    {
        const float level =
            fk::tests::rms (std::vector<float> (left.begin() + static_cast<std::ptrdiff_t> (start),
                                                left.begin() + static_cast<std::ptrdiff_t> (start + 480)));
        lowest = std::min (lowest, level);
        highest = std::max (highest, level);
    }

    REQUIRE (highest > lowest * 1.5f);
    REQUIRE (fk::tests::peak (left) < 0.6f);

    // Stop: die Drehung läuft aus.
    rotary.setSpeed (RotarySpeaker::Speed::stop);

    for (int i = 0; i < 20; ++i)
        rotary.process (left, right);

    REQUIRE (rotary.getHornRateHz() < 0.01f);
}

TEST_CASE ("PitchShifter: verschiebt um das Intervall, 0 Halbtöne lassen den Ton stehen", "[dsp][thirdwave]")
{
    const auto shiftedPitch = [] (float semitones)
    {
        fk::dsp::pitch::PitchShifter shifter;
        shifter.prepare (sampleRate);
        shifter.setSemitones (semitones);
        shifter.setGrainMs (60.0f);
        auto left = fk::tests::makeSine (220.0, sampleRate, 96000, 0.4f);
        auto right = left;
        shifter.process (left, right);

        fk::dsp::analysis::PitchTracker tracker;
        tracker.prepare (sampleRate);
        tracker.process (tailOf (left));
        return std::pair { tracker.getFrequencyHz(), fk::tests::rms (tailOf (left)) };
    };

    const auto cents = [] (float measured, double expected)
    { return 1200.0 * std::log2 (static_cast<double> (measured) / expected); };

    for (const float semitones : { 0.0f, 7.0f, 12.0f, -5.0f, -12.0f })
    {
        const auto [frequency, level] = shiftedPitch (semitones);
        INFO (semitones << " Halbtöne: " << frequency << " Hz");
        // Einstimmiger Ton: Die Weglänge rastet auf die Periode ein. Gemessen bis 14 Cent daneben (Oktave
        // tiefer): Der Rest kommt aus der Ungenauigkeit der erkannten Periode über 13 Perioden Weg.
        REQUIRE (std::abs (cents (frequency, 220.0 * std::pow (2.0, static_cast<double> (semitones) / 12.0))) < 20.0);
        REQUIRE (level > 0.15f); // die beiden Köpfe ergänzen sich, kein Loch
        REQUIRE (level < 0.4f);
    }
}

TEST_CASE ("SignalGenerator: Sinus, Rauschen mit gleichem Effektivwert, rosa fällt 3 dB je Oktave, Sweep steigt",
           "[dsp][thirdwave]")
{
    using fk::dsp::generators::SignalGenerator;
    SignalGenerator generator;
    generator.prepare (sampleRate);
    generator.setLevelDb (-12.0f);
    const float level = std::pow (10.0f, -12.0f / 20.0f);

    std::vector<float> left (480000);
    std::vector<float> right (left.size());

    generator.setType (SignalGenerator::Type::sine);
    generator.setFrequencyHz (1000.0f);
    generator.process (left, right);
    REQUIRE (fk::tests::magnitudeAt (left, 1000.0, sampleRate) == Catch::Approx (level).margin (0.002f));
    REQUIRE (left == right);

    generator.setType (SignalGenerator::Type::whiteNoise);
    generator.process (left, right);
    REQUIRE (fk::tests::ratioDb (fk::tests::rms (left), level) == Catch::Approx (0.0f).margin (0.2f));

    generator.setType (SignalGenerator::Type::pinkNoise);
    generator.process (left, right);
    REQUIRE (fk::tests::ratioDb (fk::tests::rms (left), level) == Catch::Approx (0.0f).margin (1.5f));

    // Leistung in den Oktaven um 250 Hz und 4 kHz (über viele Frequenzen gemittelt): rosa = gleich.
    const auto octavePower = [&left] (double centre)
    {
        double sum = 0.0;

        for (int i = 0; i < 40; ++i)
        {
            const double frequency = centre * std::pow (2.0, (i - 19.5) / 40.0);
            const float magnitude =
                fk::tests::magnitudeAt (std::vector<float> (left.begin(), left.begin() + 96000), frequency, sampleRate);
            sum +=
                static_cast<double> (magnitude) * magnitude * frequency; // je Hertz gemessen, mal Bandbreite der Oktave
        }

        return sum;
    };

    REQUIRE (10.0 * std::log10 (octavePower (4000.0) / octavePower (250.0)) == Catch::Approx (0.0).margin (2.5));

    // Sweep über 2 s: am Anfang tief, am Ende hoch (Nulldurchgänge zählen).
    generator.reset();
    generator.setType (SignalGenerator::Type::sweep);
    generator.setSweepSeconds (2.0f);
    std::vector<float> sweep (96000);
    std::vector<float> sweepRight (96000);
    generator.process (sweep, sweepRight);
    const auto crossings = [&sweep] (std::size_t from, std::size_t to)
    {
        int count = 0;

        for (std::size_t i = from + 1; i < to; ++i)
            if ((sweep[i - 1] < 0.0f) != (sweep[i] < 0.0f))
                ++count;

        return count;
    };

    REQUIRE (crossings (0, 9600) < 40);        // erste 0,2 s: 20 bis 40 Hz
    REQUIRE (crossings (86400, 96000) > 2000); // letzte 0,2 s: über 10 kHz
}
