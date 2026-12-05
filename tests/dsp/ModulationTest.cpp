#include "fk/dsp/filters/AutoFilter.h"
#include "fk/dsp/modulation/Chorus.h"
#include "fk/dsp/modulation/Phaser.h"
#include "fk/dsp/modulation/Tremolo.h"
#include "fk/dsp/nonlinear/Bitcrusher.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;

/// Kleinster und größter Blockpegel (RMS über 480 Samples) in der zweiten Hälfte.
std::pair<float, float> levelRange (const std::vector<float>& samples)
{
    float lowest = 10.0f;
    float highest = 0.0f;

    for (std::size_t start = samples.size() / 2; start + 480 <= samples.size(); start += 480)
    {
        const float level =
            fk::tests::rms (std::vector<float> (samples.begin() + static_cast<std::ptrdiff_t> (start),
                                                samples.begin() + static_cast<std::ptrdiff_t> (start + 480)));
        lowest = std::min (lowest, level);
        highest = std::max (highest, level);
    }

    return { lowest, highest };
}
} // namespace

TEST_CASE ("Chorus: Mix 0 ist das Original, mit Mix schwebt der Pegel, links und rechts unterscheiden sich",
           "[dsp][modulation]")
{
    using fk::dsp::modulation::Chorus;
    const auto input = fk::tests::makeSine (440.0, sampleRate, 96000, 0.5f);

    Chorus chorus;
    chorus.setSettings ({ .mix = 0.0f });
    chorus.prepare (sampleRate);
    auto left = input;
    auto right = input;
    chorus.process (left, right);
    REQUIRE (left == input);

    chorus.setSettings ({ .depth = 0.5f, .rateHz = 1.0f, .mix = 0.5f });
    chorus.reset();
    left = input;
    right = input;
    chorus.process (left, right);
    const auto [lowest, highest] = levelRange (left);
    REQUIRE (highest > lowest * 1.05f); // Schwebung: der Pegel schwankt
    REQUIRE (fk::tests::peak (left) < 1.0f);
    REQUIRE (left != right);
}

TEST_CASE ("Chorus als Flanger: Kammfilter löscht die halbe Periodenfrequenz aus", "[dsp][modulation]")
{
    // Feste Verzögerung 1 ms ohne Schwankung: Auslöschung bei 500 Hz, Verdopplung bei 1 kHz.
    using fk::dsp::modulation::Chorus;
    const auto gainAt = [] (double frequency)
    {
        Chorus flanger;
        flanger.setSettings ({ .delayMs = 1.0f, .depth = 0.0f, .mix = 0.5f, .voices = 1 });
        flanger.prepare (sampleRate);
        auto left = fk::tests::makeSine (frequency, sampleRate, 24000, 0.5f);
        auto right = left;
        flanger.process (left, right);
        return fk::tests::ratioDb (fk::tests::rms (std::vector<float> (left.begin() + 12000, left.end())),
                                   0.5f / std::sqrt (2.0f));
    };

    REQUIRE (gainAt (500.0) < -25.0f);
    REQUIRE (gainAt (1000.0) == Catch::Approx (0.0f).margin (0.3f));
}

TEST_CASE ("Phaser: Kerben wandern, Mix 0 ist das Original", "[dsp][modulation]")
{
    using fk::dsp::modulation::Phaser;
    const auto input = fk::tests::makeSine (800.0, sampleRate, 240000, 0.5f);

    Phaser phaser;
    phaser.setSettings ({ .mix = 0.0f });
    phaser.prepare (sampleRate);
    auto left = input;
    auto right = input;
    phaser.process (left, right);
    REQUIRE (left == input);

    phaser.setSettings (
        { .stages = 6, .centreHz = 800.0f, .depth = 0.8f, .rateHz = 0.5f, .feedback = 0.0f, .mix = 0.5f });
    phaser.reset();
    left = input;
    right = input;
    phaser.process (left, right);
    const auto [lowest, highest] = levelRange (left);
    REQUIRE (lowest < highest * 0.3f); // eine Kerbe zieht über den Ton
    REQUIRE (fk::tests::peak (left) <= 0.51f);
}

TEST_CASE ("Tremolo: Tiefe bestimmt das Tal, Auto-Pan läuft gegenläufig", "[dsp][modulation]")
{
    using fk::dsp::modulation::Tremolo;
    const auto input = fk::tests::makeSine (1000.0, sampleRate, 96000, 0.5f);

    Tremolo tremolo;
    tremolo.setSettings ({ .rateHz = 2.0f, .depth = 1.0f });
    tremolo.prepare (sampleRate);
    auto left = input;
    auto right = input;
    tremolo.process (left, right);
    const auto [lowest, highest] = levelRange (left);
    REQUIRE (lowest < 0.02f);
    REQUIRE (highest == Catch::Approx (0.5f / std::sqrt (2.0f)).margin (0.02f));
    REQUIRE (left == right);

    // Auto-Pan: Wo links laut ist, ist rechts leise; die Summe der Leistungen bleibt etwa gleich.
    tremolo.setSettings ({ .rateHz = 2.0f, .depth = 1.0f, .stereoPhase = 0.5f });
    tremolo.reset();
    left = input;
    right = input;
    tremolo.process (left, right);
    const std::vector<float> leftBlock (left.begin() + 6000 - 240,
                                        left.begin() + 6000 + 240); // Viertelperiode: links voll
    const std::vector<float> rightBlock (right.begin() + 6000 - 240, right.begin() + 6000 + 240);
    REQUIRE (fk::tests::rms (leftBlock) > 0.3f);
    REQUIRE (fk::tests::rms (rightBlock) < 0.02f);
}

TEST_CASE ("AutoFilter: Tiefpass dämpft Höhen, der Pegel öffnet das Filter", "[dsp][modulation]")
{
    using fk::dsp::filters::AutoFilter;

    const auto levelOf = [] (float amplitude, float envelopeOctaves)
    {
        AutoFilter filter;
        filter.setSettings ({ .cutoffHz = 300.0f, .resonance = 0.2f, .envelopeOctaves = envelopeOctaves });
        filter.prepare (sampleRate);
        auto left = fk::tests::makeSine (3000.0, sampleRate, 48000, amplitude);
        auto right = left;
        filter.process (left, right);
        return fk::tests::ratioDb (fk::tests::rms (std::vector<float> (left.begin() + 24000, left.end())),
                                   amplitude / std::sqrt (2.0f));
    };

    // 3 kHz bei Eckfrequenz 300 Hz: gut drei Oktaven darüber, etwa −40 dB.
    REQUIRE (levelOf (0.5f, 0.0f) < -30.0f);
    // Mit +4 Oktaven je Vollaussteuerung öffnet ein lautes Signal das Filter deutlich.
    REQUIRE (levelOf (0.9f, 4.0f) > levelOf (0.9f, 0.0f) + 20.0f);
    // Ein leises öffnet es kaum.
    REQUIRE (levelOf (0.02f, 4.0f) < levelOf (0.02f, 0.0f) + 3.0f);
}

TEST_CASE ("Bitcrusher: Stufen bei wenig Bits, Halten bei niedriger Rate, 24 Bit ist das Original", "[dsp][modulation]")
{
    using fk::dsp::nonlinear::Bitcrusher;
    const auto input = fk::tests::makeSine (441.0, sampleRate, 4800, 0.9f);

    Bitcrusher crusher;
    crusher.prepare (sampleRate);
    crusher.setBits (24.0f);
    crusher.setRateHz (48000.0f);
    auto left = input;
    auto right = input;
    crusher.process (left, right);
    REQUIRE (left == input);

    // 3 Bit: acht Stufen im Abstand 0,25; jeder Wert liegt auf einer.
    crusher.setBits (3.0f);
    left = input;
    right = input;
    crusher.process (left, right);

    for (const float sample : left)
        REQUIRE (std::abs (sample / 0.25f - std::round (sample / 0.25f)) < 1e-5f);

    // 4,8 kHz: jeder Wert wird zehn Samples gehalten.
    crusher.setBits (24.0f);
    crusher.setRateHz (4800.0f);
    crusher.reset();
    left = input;
    right = input;
    crusher.process (left, right);
    int changes = 0;

    for (std::size_t i = 1; i < left.size(); ++i)
        if (left[i] != left[i - 1])
            ++changes;

    REQUIRE (changes == Catch::Approx (480).margin (3));
}
