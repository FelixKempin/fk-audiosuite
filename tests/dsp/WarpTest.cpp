#include "fk/dsp/analysis/OnsetDetector.h"
#include "fk/dsp/warp/WarpMap.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <numbers>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;
using namespace fk::dsp::warp;

/// Schläge an den gegebenen Zeiten: ein kurzes Rauschen (Anschlag) plus ein Ton, der in 120 ms abklingt.
std::vector<float> makeHits (double seconds, const std::vector<double>& times, float level = 0.5f)
{
    std::vector<float> signal (static_cast<std::size_t> (seconds * sampleRate), 0.0f);
    unsigned int random = 77;

    for (const double time : times)
    {
        const auto start = static_cast<std::size_t> (time * sampleRate);

        for (std::size_t i = 0; start + i < signal.size() && i < 9600; ++i)
        {
            const double t = static_cast<double> (i) / sampleRate;
            random = random * 1664525u + 1013904223u;
            const double noise = (static_cast<double> (random >> 8) / 8388608.0 - 1.0) * std::exp (-t * 400.0);
            const double tone = std::sin (2.0 * std::numbers::pi * 180.0 * t) * std::exp (-t * 25.0);
            signal[start + i] += level * static_cast<float> (0.5 * noise + 0.7 * tone);
        }
    }

    return signal;
}
} // namespace

TEST_CASE ("OnsetDetector: findet Schläge auf wenige Millisekunden, auch über einem Dauerton", "[dsp][warp]")
{
    const std::vector<double> times { 0.25, 0.75, 1.1, 1.5, 2.3 };
    auto signal = makeHits (3.0, times);
    auto onsets = fk::dsp::analysis::detectOnsets (signal, sampleRate);

    REQUIRE (onsets.size() == times.size());

    for (std::size_t i = 0; i < times.size(); ++i)
        REQUIRE (onsets[i] == Catch::Approx (times[i]).margin (0.006));

    // Mit einem lauten Basston darunter (Höhenbetonung): dieselben Schläge.
    const auto bass = fk::tests::makeSine (60.0, sampleRate, signal.size(), 0.4f);

    for (std::size_t i = 0; i < signal.size(); ++i)
        signal[i] += bass[i];

    onsets = fk::dsp::analysis::detectOnsets (signal, sampleRate);
    REQUIRE (onsets.size() == times.size());

    for (std::size_t i = 0; i < times.size(); ++i)
        REQUIRE (onsets[i] == Catch::Approx (times[i]).margin (0.006));

    // Stille und ein reiner Dauerton: nichts (der Einsatz des Tons am Anfang zählt als einer).
    REQUIRE (fk::dsp::analysis::detectOnsets (std::vector<float> (48000, 0.0f), sampleRate).empty());
    REQUIRE (
        fk::dsp::analysis::detectOnsets (std::vector<float> (bass.begin() + 4800, bass.end()), sampleRate).size() <= 1);

    // Empfindlichkeit: ein leiser Schlag neben lauten wird erst bei hoher Empfindlichkeit zu einem eigenen Marker,
    // wenn er kaum aus dem Ausklang des vorigen ragt.
    auto mixed = makeHits (2.0, { 0.3, 1.2 });
    const auto soft = makeHits (2.0, { 0.36 }, 0.01f); // 34 dB leiser als die Schläge daneben

    for (std::size_t i = 0; i < mixed.size(); ++i)
        mixed[i] += soft[i];

    REQUIRE (fk::dsp::analysis::detectOnsets (mixed, sampleRate, 0.0f).size() == 2);
    REQUIRE (fk::dsp::analysis::detectOnsets (mixed, sampleRate, 1.0f).size() == 3);
}

TEST_CASE ("WarpMap: ohne Marker unverändert, Marker heften, dazwischen gleichmäßig", "[dsp][warp]")
{
    WarpMap map (10.0);
    REQUIRE (map.toWarped (3.7) == Catch::Approx (3.7));
    REQUIRE (map.getWarpedLength() == Catch::Approx (10.0));
    REQUIRE (map.stretchAt (5.0) == Catch::Approx (1.0));

    // Die Stelle 4 s soll bei 5 s erklingen: davor gedehnt (5/4), dahinter gestaucht (5/6), das Ende bleibt.
    REQUIRE (map.setMarkers ({ { 4.0, 5.0 } }));
    REQUIRE (map.toWarped (4.0) == Catch::Approx (5.0));
    REQUIRE (map.toWarped (2.0) == Catch::Approx (2.5));
    REQUIRE (map.toWarped (10.0) == Catch::Approx (11.0)); // hinter dem letzten Marker in Originalgeschwindigkeit
    REQUIRE (map.stretchAt (1.0) == Catch::Approx (1.25));
    REQUIRE (map.stretchAt (7.0) == Catch::Approx (1.0));
    REQUIRE (map.getWarpedLength() == Catch::Approx (11.0));

    // Ein Marker am Ende heftet das Ende: der Clip bleibt 10 s lang.
    REQUIRE (map.setMarkers ({ { 4.0, 5.0 }, { 10.0, 10.0 } }));
    REQUIRE (map.toWarped (7.0) == Catch::Approx (7.5));
    REQUIRE (map.stretchAt (7.0) == Catch::Approx (5.0 / 6.0));
    REQUIRE (map.getWarpedLength() == Catch::Approx (10.0));

    // Hin und zurück.
    for (const double source : { 0.0, 1.3, 4.0, 6.6, 10.0 })
        REQUIRE (map.toSource (map.toWarped (source)) == Catch::Approx (source).margin (1e-9));

    // Ungültig: überholen, zu stark strecken, außerhalb der Aufnahme. Die Karte bleibt, wie sie war.
    REQUIRE_FALSE (map.setMarkers ({ { 2.0, 6.0 }, { 4.0, 5.0 } })); // 4 s vor 2 s
    REQUIRE_FALSE (map.setMarkers ({ { 1.0, 5.0 } }));               // fünffach gedehnt
    REQUIRE_FALSE (map.setMarkers ({ { 8.0, 1.0 } }));               // achtfach gestaucht
    REQUIRE_FALSE (map.setMarkers ({ { 12.0, 12.0 } }));
    REQUIRE (map.toWarped (4.0) == Catch::Approx (5.0));
    REQUIRE (map.getMarkers().size() == 2);
}

TEST_CASE ("Audio quantisieren: Einschwinger rücken aufs Raster, weit entfernte bleiben", "[dsp][warp]")
{
    // Raster 0,5 s. Gespielt: leicht daneben, einer weit daneben (0,25 s).
    const std::array<double, 4> onsets { 0.53, 0.96, 1.52, 2.25 };

    const auto full = quantizeOnsets (onsets, 4.0, 0.5, 0.0, 1.0f, 0.1);
    REQUIRE (full.size() == 4);
    REQUIRE (full[0] == WarpMarker { 0.53, 0.5 });
    REQUIRE (full[1].warpedSeconds == Catch::Approx (1.0));
    REQUIRE (full[2].warpedSeconds == Catch::Approx (1.5));
    REQUIRE (full[3].warpedSeconds == Catch::Approx (2.25)); // zu weit vom Raster: bleibt

    const auto half = quantizeOnsets (onsets, 4.0, 0.5, 0.0, 0.5f, 0.1);
    REQUIRE (half[0].warpedSeconds == Catch::Approx (0.515));
    REQUIRE (half[1].warpedSeconds == Catch::Approx (0.98));

    // Das Ergebnis ist eine gültige Karte, und die Einschwinger erklingen auf dem Raster.
    WarpMap map (4.0);
    REQUIRE (map.setMarkers (full));
    REQUIRE (map.toWarped (0.96) == Catch::Approx (1.0));

    // Zwei Einschwinger, die auf dieselbe Linie wollen: der zweite wird ausgelassen (er würde den ersten einholen).
    const std::array<double, 2> crowded { 0.46, 0.54 };
    const auto kept = quantizeOnsets (crowded, 4.0, 0.5);
    REQUIRE (kept.size() == 1);
    REQUIRE (kept[0].sourceSeconds == Catch::Approx (0.46));

    // Raster mit Versatz.
    const std::array<double, 1> single { 1.07 };
    REQUIRE (quantizeOnsets (single, 4.0, 0.5, 0.1)[0].warpedSeconds == Catch::Approx (1.1));
}
