#include "fk/dsp/reverb/RoomReverb.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <span>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;
using fk::dsp::reverb::RoomReverb;

struct Response
{
    std::vector<float> left;
    std::vector<float> right;
};

/// Antwort auf einen Impuls (auf dem gewählten Kanal), seconds lang.
Response impulseResponse (RoomReverb& reverb, double seconds, bool leftOnly = false)
{
    const auto length = static_cast<std::size_t> (seconds * sampleRate);
    std::vector<float> inLeft (length, 0.0f);
    std::vector<float> inRight (length, 0.0f);
    inLeft[0] = 1.0f;
    inRight[0] = leftOnly ? 0.0f : 1.0f;
    Response response { std::vector<float> (length), std::vector<float> (length) };

    for (std::size_t position = 0; position < length; position += 256)
    {
        const std::size_t count = std::min<std::size_t> (256, length - position);
        reverb.process ({ inLeft.data() + position, count },
                        { inRight.data() + position, count },
                        { response.left.data() + position, count },
                        { response.right.data() + position, count });
    }

    return response;
}

/// Nachhallzeit aus der Abklingkurve (Schroeder: Restenergie rückwärts aufsummiert),
/// gemessen zwischen −5 und −25 dB und auf 60 dB hochgerechnet.
double measureRt60 (const std::vector<float>& response)
{
    std::vector<double> remaining (response.size());
    double sum = 0.0;

    for (std::size_t i = response.size(); i-- > 0;)
    {
        sum += static_cast<double> (response[i]) * response[i];
        remaining[i] = sum;
    }

    const auto timeAt = [&remaining] (double db)
    {
        const double target = remaining[0] * std::pow (10.0, db / 10.0);
        const auto found = std::ranges::find_if (remaining, [target] (double value) { return value <= target; });
        return static_cast<double> (found - remaining.begin()) / sampleRate;
    };

    return (timeAt (-25.0) - timeAt (-5.0)) * 3.0;
}
} // namespace

TEST_CASE ("RoomReverb: Nachhallzeit folgt Decay in jedem Profil, bleibt endlich", "[dsp][roomreverb]")
{
    for (const auto profile : { RoomReverb::Profile::room,
                                RoomReverb::Profile::chamber,
                                RoomReverb::Profile::hall,
                                RoomReverb::Profile::cathedral,
                                RoomReverb::Profile::plate,
                                RoomReverb::Profile::ambience })
    {
        RoomReverb reverb;
        reverb.setSettings ({ .profile = profile,
                              .preDelayMs = 0.0f,
                              .decaySeconds = 1.5f,
                              .dampingHz = 20000.0f,
                              .lowCutHz = 20.0f,
                              .modulation = 0.0f,
                              .earlyLevel = 0.0f });
        reverb.prepare (sampleRate);
        const auto response = impulseResponse (reverb, 4.0);

        INFO ("Profil " << static_cast<int> (profile));
        REQUIRE (std::isfinite (fk::tests::peak (response.left)));
        REQUIRE (fk::tests::peak (response.left) < 2.0f);
        REQUIRE (measureRt60 (response.left) == Catch::Approx (1.5).epsilon (0.2));
    }
}

TEST_CASE ("RoomReverb: Bass Decay verlängert nur den Bass, Damping verkürzt die Höhen", "[dsp][roomreverb]")
{
    // Energie eines Tons im späten Nachhall (1,0 bis 1,5 s nach einem kurzen Tonstoß).
    const auto lateEnergy = [] (double frequency, float bassDecay, float dampingHz)
    {
        RoomReverb reverb;
        reverb.setSettings ({ .preDelayMs = 0.0f,
                              .decaySeconds = 1.0f,
                              .dampingHz = dampingHz,
                              .bassDecay = bassDecay,
                              .lowCutHz = 20.0f,
                              .modulation = 0.0f,
                              .earlyLevel = 0.0f });
        reverb.prepare (sampleRate);

        auto burst = fk::tests::makeSine (frequency, sampleRate, 72000, 0.5f);
        std::fill (burst.begin() + 9600, burst.end(), 0.0f);
        std::vector<float> left (burst.size());
        std::vector<float> right (burst.size());
        reverb.process (burst, burst, left, right);

        const std::vector<float> tail (left.begin() + 48000 + 9600, left.end());
        return fk::tests::rms (tail);
    };

    // Bass (80 Hz): mit Bass Decay 2 deutlich mehr Rest als mit 0,5.
    REQUIRE (fk::tests::ratioDb (lateEnergy (80.0, 2.0f, 20000.0f), lateEnergy (80.0, 0.5f, 20000.0f)) > 20.0f);
    // Mitten (1 kHz) kümmert das kaum.
    REQUIRE (std::abs (fk::tests::ratioDb (lateEnergy (1000.0, 2.0f, 20000.0f), lateEnergy (1000.0, 0.5f, 20000.0f))) <
             6.0f);
    // Höhen (6 kHz): mit Damping bei 2 kHz deutlich weniger Rest.
    REQUIRE (fk::tests::ratioDb (lateEnergy (6000.0, 1.0f, 2000.0f), lateEnergy (6000.0, 1.0f, 20000.0f)) < -20.0f);
}

TEST_CASE ("RoomReverb: frühe Reflexionen je Profil, Eingang bleibt seitenrichtig, Width 0 ist mono",
           "[dsp][roomreverb]")
{
    const auto earlyOnly = [] (RoomReverb::Profile profile)
    {
        RoomReverb reverb;
        reverb.setSettings ({ .profile = profile, .preDelayMs = 0.0f, .lowCutHz = 20.0f, .earlyLevel = 1.0f });
        reverb.prepare (sampleRate);
        return impulseResponse (reverb, 0.5);
    };

    // Nur frühe Reflexionen: Der Saal hat welche, die Platte nicht; nach 250 ms ist alles vorbei.
    const auto hall = earlyOnly (RoomReverb::Profile::hall);
    REQUIRE (fk::tests::peak (hall.left) > 0.1f);
    REQUIRE (fk::tests::peak (std::vector<float> (hall.left.begin() + 12000, hall.left.end())) < 1e-4f);
    REQUIRE (fk::tests::peak (earlyOnly (RoomReverb::Profile::plate).left) < 1e-6f);

    // Die Kirche beginnt später als der kleine Raum.
    const auto firstEcho = [] (const std::vector<float>& response) {
        return std::ranges::find_if (response, [] (float value) { return std::abs (value) > 0.01f; }) -
               response.begin();
    };
    REQUIRE (firstEcho (earlyOnly (RoomReverb::Profile::cathedral).left) >
             firstEcho (earlyOnly (RoomReverb::Profile::room).left) * 3);

    // Impuls nur links: Der Hall beginnt links lauter als rechts (erste 30 ms des Nachhalls).
    RoomReverb reverb;
    reverb.setSettings ({ .preDelayMs = 0.0f, .lowCutHz = 20.0f, .earlyLevel = 0.5f });
    reverb.prepare (sampleRate);
    const auto oneSided = impulseResponse (reverb, 1.0, true);
    const std::vector<float> startLeft (oneSided.left.begin(), oneSided.left.begin() + 2400);
    const std::vector<float> startRight (oneSided.right.begin(), oneSided.right.begin() + 2400);
    REQUIRE (fk::tests::rms (startLeft) > fk::tests::rms (startRight) * 1.2f);

    // Width 0: beide Kanäle gleich.
    RoomReverb mono;
    mono.setSettings ({ .width = 0.0f });
    mono.prepare (sampleRate);
    const auto monoResponse = impulseResponse (mono, 0.5, true);
    REQUIRE (monoResponse.left == monoResponse.right);
}

TEST_CASE ("RoomReverb: Freeze hält den Hall, Ducking senkt ihn unter lautem Signal", "[dsp][roomreverb]")
{
    RoomReverb reverb;
    RoomReverb::Settings settings { .preDelayMs = 0.0f, .decaySeconds = 0.5f, .modulation = 0.0f, .earlyLevel = 0.0f };
    reverb.setSettings (settings);
    reverb.prepare (sampleRate);

    const auto noiseLike = fk::tests::makeSine (700.0, sampleRate, 24000, 0.5f);
    std::vector<float> left (24000);
    std::vector<float> right (24000);
    reverb.process (noiseLike, noiseLike, left, right);

    // Einfrieren, dann drei Sekunden Stille: Der Pegel bleibt (ohne Freeze wären es −360 dB).
    settings.freeze = true;
    reverb.setSettings (settings);
    const std::vector<float> silence (48000, 0.0f);
    std::vector<float> frozenLeft (48000);
    std::vector<float> frozenRight (48000);
    reverb.process (silence, silence, frozenLeft, frozenRight);
    const float early = fk::tests::rms (std::vector<float> (frozenLeft.begin(), frozenLeft.begin() + 12000));
    reverb.process (silence, silence, frozenLeft, frozenRight);
    reverb.process (silence, silence, frozenLeft, frozenRight);
    const float late = fk::tests::rms (std::vector<float> (frozenLeft.begin() + 36000, frozenLeft.end()));
    REQUIRE (early > 0.001f);
    // Die Energie im Netzwerk bleibt; am Ausgang schwankt sie leicht, je nachdem wie sich die Leitungen mischen.
    REQUIRE (fk::tests::ratioDb (late, early) == Catch::Approx (0.0f).margin (3.0f));

    // Ducking: Unter einem lauten Dauerton ist der Hall deutlich leiser als ohne.
    const auto wetLevel = [&noiseLike] (float ducking)
    {
        RoomReverb ducked;
        ducked.setSettings ({ .decaySeconds = 1.0f, .ducking = ducking });
        ducked.prepare (sampleRate);
        std::vector<float> outLeft (24000);
        std::vector<float> outRight (24000);
        ducked.process (noiseLike, noiseLike, outLeft, outRight);
        return fk::tests::rms (std::vector<float> (outLeft.begin() + 12000, outLeft.end()));
    };

    REQUIRE (fk::tests::ratioDb (wetLevel (1.0f), wetLevel (0.0f)) < -10.0f);
}
