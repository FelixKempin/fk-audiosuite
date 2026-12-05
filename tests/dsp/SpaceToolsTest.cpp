#include "fk/dsp/delay/StereoDelay.h"
#include "fk/dsp/delay/TubeDelay.h"
#include "fk/dsp/spatial/StereoEnhancer.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;

/// Stelle des ersten Samples mit Betrag über threshold.
std::size_t firstAbove (const std::vector<float>& samples, float threshold)
{
    return static_cast<std::size_t> (
        std::ranges::find_if (samples, [threshold] (float value) { return std::abs (value) > threshold; }) -
        samples.begin());
}
} // namespace

TEST_CASE ("StereoDelay: rechte Zeit als Faktor, Ducking senkt das Echo unter lautem Signal", "[dsp][delay2]")
{
    fk::dsp::delay::StereoDelay delay;
    delay.setSettings (
        { .delaySeconds = 0.1f, .feedback = 0.0f, .lowCutHz = 20.0f, .highCutHz = 20000.0f, .rightTimeRatio = 1.5f });
    delay.prepare (sampleRate);

    std::vector<float> in (24000, 0.0f);
    in[0] = 1.0f;
    std::vector<float> left (in.size());
    std::vector<float> right (in.size());
    delay.process (in, in, left, right);

    REQUIRE (firstAbove (left, 0.3f) == Catch::Approx (4800).margin (2));
    REQUIRE (firstAbove (right, 0.3f) == Catch::Approx (7200).margin (2));

    const auto echoLevel = [] (float ducking)
    {
        fk::dsp::delay::StereoDelay ducked;
        ducked.setSettings (
            { .delaySeconds = 0.05f, .feedback = 0.3f, .lowCutHz = 20.0f, .highCutHz = 20000.0f, .ducking = ducking });
        ducked.prepare (sampleRate);
        const auto tone = fk::tests::makeSine (500.0, sampleRate, 24000, 0.5f);
        std::vector<float> outLeft (tone.size());
        std::vector<float> outRight (tone.size());
        ducked.process (tone, tone, outLeft, outRight);
        return fk::tests::rms (std::vector<float> (outLeft.begin() + 12000, outLeft.end()));
    };

    REQUIRE (fk::tests::ratioDb (echoLevel (1.0f), echoLevel (0.0f)) < -10.0f);
}

TEST_CASE ("TubeDelay: Echo zur eingestellten Zeit, Wiederholungen werden dumpfer", "[dsp][delay2]")
{
    fk::dsp::delay::TubeDelay delay;
    delay.setSettings (
        { .delaySeconds = 0.1f, .feedback = 0.6f, .driveDb = 6.0f, .toneHz = 2500.0f, .wowFlutter = 0.0f });
    delay.prepare (sampleRate);

    // Kurzer heller Tonstoß (4 kHz) mit dunklem Anteil (400 Hz).
    std::vector<float> in (48000, 0.0f);
    const auto high = fk::tests::makeSine (4000.0, sampleRate, 960, 0.3f);
    const auto low = fk::tests::makeSine (400.0, sampleRate, 960, 0.3f);

    for (std::size_t i = 0; i < 960; ++i)
        in[i] = high[i] + low[i];

    std::vector<float> left (in.size());
    std::vector<float> right (in.size());
    delay.process (in, in, left, right);

    REQUIRE (firstAbove (left, 0.02f) == Catch::Approx (4800).margin (60));

    // Verhältnis Höhen zu Tiefen im ersten und im dritten Echo: Es fällt deutlich.
    const auto balance = [&left] (std::size_t start)
    {
        const std::vector<float> echo (left.begin() + static_cast<std::ptrdiff_t> (start),
                                       left.begin() + static_cast<std::ptrdiff_t> (start) + 960);
        return fk::tests::ratioDb (fk::tests::magnitudeAt (echo, 4000.0, sampleRate),
                                   fk::tests::magnitudeAt (echo, 400.0, sampleRate));
    };

    REQUIRE (balance (4800 * 3) < balance (4800) - 6.0f);
}

TEST_CASE ("TubeDelay: Rückkopplung über 100 % schaukelt auf und bleibt begrenzt", "[dsp][delay2]")
{
    fk::dsp::delay::TubeDelay delay;
    delay.setSettings (
        { .delaySeconds = 0.05f, .feedback = 1.1f, .driveDb = 12.0f, .toneHz = 4000.0f, .wowFlutter = 0.3f });
    delay.prepare (sampleRate);

    auto in = fk::tests::makeSine (600.0, sampleRate, 480000, 0.3f);
    std::fill (in.begin() + 4800, in.end(), 0.0f);
    std::vector<float> left (in.size());
    std::vector<float> right (in.size());
    delay.process (in, in, left, right);

    // Nach zehn Sekunden ohne Eingang klingt es noch (Selbstoszillation), aber weit unter Übersteuerung.
    const std::vector<float> tail (left.begin() + 432000, left.end());
    REQUIRE (std::isfinite (fk::tests::peak (left)));
    REQUIRE (fk::tests::rms (tail) > 0.01f);
    REQUIRE (fk::tests::peak (left) < 2.0f);
}

TEST_CASE ("StereoEnhancer: Breite, Bass Mono, Enhance bleibt monokompatibel, Korrelation", "[dsp][stereo]")
{
    using fk::dsp::spatial::StereoEnhancer;

    // Reines Seitensignal: links = −rechts.
    const auto sideSignal = [] (double frequency)
    {
        auto left = fk::tests::makeSine (frequency, sampleRate, 48000, 0.25f);
        auto right = left;
        for (float& sample : right)
            sample = -sample;
        return std::pair { left, right };
    };

    StereoEnhancer enhancer;
    enhancer.prepare (sampleRate);

    // Width 1: unverändert. Width 0: die Seite verschwindet. Width 2: doppelt.
    auto [left, right] = sideSignal (1000.0);
    const auto original = left;
    enhancer.process (left, right);
    REQUIRE (fk::tests::peak (left) == Catch::Approx (0.25f).margin (0.001f));
    REQUIRE (enhancer.getCorrelation() == Catch::Approx (-1.0f).margin (0.01f));

    enhancer.setWidth (0.0f);
    std::tie (left, right) = sideSignal (1000.0);
    enhancer.process (left, right);
    REQUIRE (fk::tests::peak (left) < 1e-6f);

    enhancer.setWidth (2.0f);
    std::tie (left, right) = sideSignal (1000.0);
    enhancer.process (left, right);
    REQUIRE (fk::tests::peak (left) == Catch::Approx (0.5f).margin (0.002f));

    // Bass Mono bei 200 Hz: ein Seitensignal bei 50 Hz verschwindet fast, eines bei 2 kHz bleibt.
    enhancer.setWidth (1.0f);
    enhancer.setBassMonoHz (200.0f);
    std::tie (left, right) = sideSignal (50.0);
    enhancer.process (left, right);
    REQUIRE (fk::tests::rms (std::vector<float> (left.begin() + 24000, left.end())) < 0.02f);
    std::tie (left, right) = sideSignal (2000.0);
    enhancer.process (left, right);
    REQUIRE (fk::tests::rms (std::vector<float> (left.begin() + 24000, left.end())) ==
             Catch::Approx (0.25f / std::sqrt (2.0f)).margin (0.01f));

    // Enhance auf einem Monosignal: Die Kanäle unterscheiden sich, ihre Summe ist das Original.
    StereoEnhancer widener;
    widener.prepare (sampleRate);
    widener.setEnhance (1.0f);
    auto monoLeft = fk::tests::makeSine (1000.0, sampleRate, 48000, 0.25f);
    auto monoRight = monoLeft;
    const auto mono = monoLeft;
    widener.process (monoLeft, monoRight);
    REQUIRE (monoLeft != monoRight);
    REQUIRE (widener.getCorrelation() < 0.9f);

    for (std::size_t i = 0; i < mono.size(); i += 97)
        REQUIRE (0.5f * (monoLeft[i] + monoRight[i]) == Catch::Approx (mono[i]).margin (1e-6f));
}
