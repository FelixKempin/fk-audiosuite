#include "fk/dsp/dynamics/Compressor.h"
#include "fk/dsp/dynamics/EnvelopeFollower.h"
#include "fk/dsp/dynamics/GainComputer.h"
#include "fk/dsp/dynamics/Limiter.h"
#include "fk/dsp/dynamics/SlidingMaximum.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <numbers>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;
} // namespace

TEST_CASE ("GainComputer: unter dem Threshold keine Absenkung, darüber nach Ratio", "[dsp]")
{
    fk::dsp::dynamics::GainComputer computer;
    computer.setThresholdDb (-20.0f);
    computer.setRatio (4.0f);
    computer.setKneeDb (0.0f);

    REQUIRE (computer.computeGainReductionDb (-30.0f) == Catch::Approx (0.0f));
    // 12 dB über Threshold bei Ratio 4: Ausgang steigt nur 3 dB → 9 dB Absenkung.
    REQUIRE (computer.computeGainReductionDb (-8.0f) == Catch::Approx (-9.0f));
}

TEST_CASE ("GainComputer: weiches Knie beginnt vor dem Threshold und ist stetig", "[dsp]")
{
    fk::dsp::dynamics::GainComputer computer;
    computer.setThresholdDb (-20.0f);
    computer.setRatio (2.0f);
    computer.setKneeDb (10.0f);

    REQUIRE (computer.computeGainReductionDb (-26.0f) == Catch::Approx (0.0f));
    REQUIRE (computer.computeGainReductionDb (-22.0f) < 0.0f);
    REQUIRE (computer.computeGainReductionDb (-22.0f) > computer.computeGainReductionDb (-18.0f));
    // Am Knie-Ende (+5 dB) muss die Kurve nahtlos in die Gerade übergehen: -0,5 * 5 = -2,5 dB.
    REQUIRE (computer.computeGainReductionDb (-15.0f) == Catch::Approx (-2.5f).margin (1e-4));
}

TEST_CASE ("EnvelopeFollower: steigt mit Attack, fällt mit Release", "[dsp]")
{
    fk::dsp::dynamics::EnvelopeFollower follower;
    follower.prepare (sampleRate);
    follower.setAttackMs (10.0);
    follower.setReleaseMs (100.0);

    // Nach einer Attack-Zeit (480 Samples) sind etwa 63 % erreicht.
    float value = 0.0f;
    for (int i = 0; i < 480; ++i)
        value = follower.processSample (1.0f);
    REQUIRE (value == Catch::Approx (0.632f).margin (0.01f));

    // Dann Stille: nach einer Release-Zeit ist noch etwa 37 % des Werts übrig.
    const float before = value;
    for (int i = 0; i < 4800; ++i)
        value = follower.processSample (0.0f);
    REQUIRE (value == Catch::Approx (before * 0.368f).margin (0.01f));
}

TEST_CASE ("Compressor: senkt einen lauten Sinus ab und lässt einen leisen in Ruhe", "[dsp]")
{
    fk::dsp::dynamics::Compressor compressor;
    compressor.prepare (sampleRate);
    compressor.setThresholdDb (-20.0f);
    compressor.setRatio (4.0f);
    compressor.setKneeDb (0.0f);
    compressor.setAttackMs (1.0);
    compressor.setReleaseMs (50.0);

    auto loudLeft = fk::tests::makeSine (440.0, sampleRate, 48000, 1.0f); // 0 dBFS Spitze
    auto loudRight = loudLeft;
    compressor.process (loudLeft, loudRight);

    // 20 dB über Threshold bei Ratio 4 → 15 dB Absenkung (eingeschwungen).
    REQUIRE (compressor.getCurrentGainReductionDb() == Catch::Approx (-15.0f).margin (0.5f));
    const std::vector<float> settled (loudLeft.begin() + 24000, loudLeft.end());
    REQUIRE (fk::tests::peak (settled) == Catch::Approx (0.178f).margin (0.02f));

    compressor.reset();
    auto quietLeft = fk::tests::makeSine (440.0, sampleRate, 4800, 0.01f); // -40 dBFS
    auto quietRight = quietLeft;
    compressor.process (quietLeft, quietRight);
    REQUIRE (compressor.getCurrentGainReductionDb() == Catch::Approx (0.0f).margin (1e-3f));
    REQUIRE (fk::tests::peak (quietLeft) == Catch::Approx (0.01f).margin (1e-4f));
}

TEST_CASE ("Limiter: kein Sample überschreitet den Ceiling, Latenz entspricht dem Lookahead", "[dsp]")
{
    fk::dsp::dynamics::Limiter limiter;
    limiter.prepare (sampleRate, 5.0);
    limiter.setCeilingDb (-1.0f);
    limiter.setReleaseMs (50.0);

    REQUIRE (limiter.getLatencySamples() == 240);

    // Stille, dann ein plötzlicher lauter Block (+6 dB), dann wieder Stille.
    std::vector<float> left (9600, 0.0f);
    for (std::size_t i = 2400; i < 4800; ++i)
        left[i] = (i % 40 < 20) ? 2.0f : -2.0f;
    auto right = left;

    limiter.process (left, right);

    const float ceilingLinear = std::pow (10.0f, -1.0f / 20.0f);
    REQUIRE (fk::tests::peak (left) <= ceilingLinear + 1e-4f);
    REQUIRE (fk::tests::peak (right) <= ceilingLinear + 1e-4f);
    REQUIRE (fk::tests::peak (left) > ceilingLinear * 0.9f); // und er limitiert, statt nur leise zu machen
}

TEST_CASE ("SlidingMaximum: liefert das Maximum der letzten N Werte", "[dsp][dynamics2]")
{
    fk::dsp::dynamics::SlidingMaximum maximum;
    maximum.prepare (5);

    std::vector<float> values;
    unsigned int seed = 12345;

    for (int i = 0; i < 2000; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        values.push_back (static_cast<float> (seed >> 8) / 16777216.0f);
        const std::size_t first = values.size() > 5 ? values.size() - 5 : 0;
        const float expected = *std::max_element (values.begin() + static_cast<std::ptrdiff_t> (first), values.end());
        REQUIRE (maximum.push (values.back()) == expected);
    }
}

TEST_CASE ("Limiter: Absenkung kommt als Rampe, nicht als Sprung", "[dsp][dynamics2]")
{
    fk::dsp::dynamics::Limiter limiter;
    limiter.prepare (sampleRate, 5.0);
    limiter.setCeilingDb (-6.0f);
    limiter.setReleaseMs (100.0);

    // Gleichwert 0,4 (unter dem Ceiling), darauf ein kurzer Stoß auf 2,0: Die Verstärkung zeigt sich
    // am Ausgang des Gleichwerts und darf sich von Sample zu Sample nur wenig ändern.
    std::vector<float> left (4800, 0.4f);
    for (std::size_t i = 2400; i < 2410; ++i)
        left[i] = 2.0f;
    auto right = left;
    limiter.process (left, right);

    float largestStep = 0.0f;
    for (std::size_t i = 1000; i < 2400 + 240; ++i)
        largestStep = std::max (largestStep, std::abs (left[i] - left[i - 1]));

    // Volle Absenkung (Faktor 0,25) verteilt auf 235 Samples: je Sample höchstens rund 0,0013.
    REQUIRE (largestStep < 0.003f);
    REQUIRE (fk::tests::peak (left) <= std::pow (10.0f, -6.0f / 20.0f) + 1e-4f);
}

TEST_CASE ("Limiter: True Peak hält auch die Welle zwischen den Samples unter dem Ceiling", "[dsp][dynamics2]")
{
    // Sinus bei fs/4 mit 45° Versatz, Amplitude 1,0: die Samples liegen bei 0,707.
    std::vector<float> signal (9600);
    for (std::size_t i = 0; i < signal.size(); ++i)
        signal[i] =
            static_cast<float> (std::sin (std::numbers::pi * 0.5 * static_cast<double> (i) + std::numbers::pi * 0.25));

    const auto truePeakAfter = [&signal] (bool measureTruePeak)
    {
        fk::dsp::dynamics::Limiter limiter;
        limiter.prepare (sampleRate, 5.0);
        limiter.setCeilingDb (-3.0f);
        limiter.setReleaseMs (100.0);
        limiter.setTruePeak (measureTruePeak);
        auto left = signal;
        auto right = signal;
        limiter.process (left, right);

        fk::dsp::analysis::TruePeakMeter meter;
        return fk::tests::ratioDb (meter.process ({ left.data() + 4800, 4800 }), 1.0f);
    };

    // Ohne True Peak sieht der Limiter nur 0,707 (= −3 dB) und greift nicht ein: die Welle bleibt bei 0 dB.
    REQUIRE (truePeakAfter (false) > -0.5f);
    REQUIRE (truePeakAfter (true) < -2.7f);
}

TEST_CASE ("Limiter: Auto-Release lässt nach dichtem Material langsamer los", "[dsp][dynamics2]")
{
    const auto reductionAfter = [] (bool autoRelease)
    {
        fk::dsp::dynamics::Limiter limiter;
        limiter.prepare (sampleRate, 5.0);
        limiter.setCeilingDb (-6.0f);
        limiter.setReleaseMs (20.0);
        limiter.setAutoRelease (autoRelease);

        // Eine Sekunde laut, dann 100 ms leise.
        auto left = fk::tests::makeSine (200.0, sampleRate, 48000, 2.0f);
        auto right = left;
        limiter.process (left, right);
        auto quietLeft = fk::tests::makeSine (200.0, sampleRate, 4800, 0.1f);
        auto quietRight = quietLeft;
        limiter.process (quietLeft, quietRight);
        return limiter.getCurrentGainReductionDb();
    };

    REQUIRE (reductionAfter (false) > -0.5f); // 20 ms Release: längst erholt
    REQUIRE (reductionAfter (true) < -3.0f);  // träge Stufe hält noch
}

TEST_CASE ("Compressor: Hochpass im Messweg lässt Bässe ungeregelt", "[dsp][dynamics2]")
{
    const auto reductionFor = [] (double frequency, float highPassHz)
    {
        fk::dsp::dynamics::Compressor compressor;
        compressor.setThresholdDb (-20.0f);
        compressor.setRatio (4.0f);
        compressor.setDetectorHighPassHz (highPassHz);
        compressor.prepare (sampleRate);
        auto left = fk::tests::makeSine (frequency, sampleRate, 24000, 0.5f);
        auto right = left;
        compressor.process (left, right);
        return compressor.getCurrentGainReductionDb();
    };

    REQUIRE (reductionFor (50.0, 0.0f) < -6.0f);
    REQUIRE (reductionFor (50.0, 300.0f) > -1.0f);
    REQUIRE (reductionFor (2000.0, 300.0f) < -6.0f);
}

TEST_CASE ("Compressor: Vorausschau verzögert das Signal und fängt den Einschwinger", "[dsp][dynamics2]")
{
    fk::dsp::dynamics::Compressor compressor;
    compressor.prepare (sampleRate, 10.0);
    compressor.setThresholdDb (-20.0f);
    compressor.setRatio (20.0f);
    compressor.setKneeDb (0.0f);
    compressor.setAttackMs (1.0);
    compressor.setLookaheadSamples (240);
    REQUIRE (compressor.getLatencySamples() == 240);

    std::vector<float> left (4800, 0.0f);
    for (std::size_t i = 1000; i < left.size(); ++i)
        left[i] = 1.0f;
    auto right = left;
    compressor.process (left, right);

    // Der Sprung erscheint 240 Samples später und ist schon beim ersten Sample fast ganz abgesenkt
    // (240 Samples sind fünf Attack-Zeiten). Ohne Vorausschau käme er mit vollem Pegel 1,0 durch.
    REQUIRE (left[1239] == 0.0f);
    REQUIRE (left[1240] > 0.0f);
    REQUIRE (left[1240] < 0.15f);
}

TEST_CASE ("Compressor: Mix 0 lässt das Signal unverändert, Auto-Makeup hebt an", "[dsp][dynamics2]")
{
    fk::dsp::dynamics::Compressor compressor;
    compressor.prepare (sampleRate);
    compressor.setThresholdDb (-20.0f);
    compressor.setRatio (4.0f);
    compressor.setKneeDb (0.0f);
    compressor.setMix (0.0f);

    auto left = fk::tests::makeSine (1000.0, sampleRate, 4800, 0.8f);
    const auto original = left;
    auto right = left;
    compressor.process (left, right);
    REQUIRE (left == original);

    // Kennlinie bei 0 dBFS: 20 dB über dem Threshold, Ratio 4 → 15 dB Absenkung, die Hälfte davon zurück.
    REQUIRE (compressor.getAutoMakeupDb() == 0.0f);
    compressor.setAutoMakeup (true);
    REQUIRE (compressor.getAutoMakeupDb() == Catch::Approx (7.5f));
}
