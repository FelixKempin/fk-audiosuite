#include "fk/dsp/analysis/PitchTracker.h"
#include "fk/dsp/pitch/NoteCorrection.h"
#include "fk/dsp/pitch/NoteSegmenter.h"
#include "fk/dsp/pitch/PitchCurve.h"
#include "fk/dsp/pitch/PsolaShifter.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <numbers>

#include "TestSignals.h"

namespace
{
constexpr double sampleRate = 48000.0;
using namespace fk::dsp::pitch;

/// Ein Ton wie eine gesungene Stimme: Stöße im Abstand der Periode, jeder regt zwei Formanten an
/// (700 Hz und 1200 Hz, wie ein "a"). Die Tonhöhe folgt semitonesAt (Zeit in Sekunden), als
/// MIDI-Notennummer; 0 = Pause.
template <typename Function>
std::vector<float> makeVoice (double seconds, Function&& semitonesAt)
{
    const auto length = static_cast<std::size_t> (seconds * sampleRate);
    std::vector<float> signal (length, 0.0f);
    double phase = 0.0;
    // Zwei gedämpfte Resonatoren (Zweipol-Filter), angeregt von den Stößen.
    struct Resonator
    {
        double a1 = 0.0, a2 = 0.0, y1 = 0.0, y2 = 0.0;
    };
    std::array<Resonator, 2> formants;
    const std::array<double, 2> frequencies { 700.0, 1200.0 };

    for (std::size_t f = 0; f < 2; ++f)
    {
        const double radius = std::exp (-std::numbers::pi * 90.0 / sampleRate); // 90 Hz Bandbreite
        formants[f].a1 = 2.0 * radius * std::cos (2.0 * std::numbers::pi * frequencies[f] / sampleRate);
        formants[f].a2 = -radius * radius;
    }

    for (std::size_t i = 0; i < length; ++i)
    {
        const double semitones = semitonesAt (static_cast<double> (i) / sampleRate);
        double pulse = 0.0;

        if (semitones > 0.0)
        {
            phase += 440.0 * std::pow (2.0, (semitones - 69.0) / 12.0) / sampleRate;

            if (phase >= 1.0)
            {
                phase -= 1.0;
                pulse = 1.0;
            }
        }

        double sum = 0.0;

        for (Resonator& formant : formants)
        {
            const double y = pulse + formant.a1 * formant.y1 + formant.a2 * formant.y2;
            formant.y2 = formant.y1;
            formant.y1 = y;
            sum += y;
        }

        signal[i] = static_cast<float> (0.05 * sum);
    }

    return signal;
}

float pitchOf (const std::vector<float>& signal, std::size_t from, std::size_t to)
{
    fk::dsp::analysis::PitchTracker tracker;
    tracker.prepare (sampleRate);
    tracker.process ({ signal.data() + from, to - from });
    return tracker.getFrequencyHz();
}

double centsBetween (double measured, double expected)
{
    return 1200.0 * std::log2 (measured / expected);
}

double hzOf (double semitones)
{
    return 440.0 * std::pow (2.0, (semitones - 69.0) / 12.0);
}
} // namespace

TEST_CASE ("Tonhöhenkurve und Noten: drei gesungene Töne mit Pause werden als drei Noten erkannt", "[dsp][pitchedit]")
{
    // A3 (57), dann leicht zu tief gesungenes C4 (59,7 statt 60) mit Vibrato, Pause, dann E4 (64).
    const auto voice = makeVoice (2.0,
                                  [] (double t)
                                  {
                                      if (t < 0.5)
                                          return 57.0;
                                      if (t < 1.1)
                                          return 59.7 + 0.25 * std::sin (2.0 * std::numbers::pi * 5.5 * t);
                                      if (t < 1.4)
                                          return 0.0;
                                      return 64.0;
                                  });

    const PitchCurve curve = analysePitch (voice, sampleRate);
    REQUIRE (curve.size() == Catch::Approx (400).margin (2));
    REQUIRE (curve.semitones (50) == Catch::Approx (57.0f).margin (0.1f));  // bei 0,25 s
    REQUIRE_FALSE (curve.isVoiced (250));                                   // bei 1,25 s: Pause
    REQUIRE (curve.semitones (340) == Catch::Approx (64.0f).margin (0.1f)); // bei 1,7 s

    const auto notes = segmentNotes (curve);
    REQUIRE (notes.size() == 3);
    REQUIRE (notes[0].centreSemitones == Catch::Approx (57.0f).margin (0.1f));
    REQUIRE (notes[1].centreSemitones == Catch::Approx (59.7f).margin (0.15f)); // das Vibrato teilt die Note nicht
    REQUIRE (notes[2].centreSemitones == Catch::Approx (64.0f).margin (0.1f));

    // Die Grenze zwischen der ersten und zweiten Note liegt bei 0,5 s, die dritte beginnt nach der Pause.
    REQUIRE (static_cast<double> (notes[1].firstFrame) * curve.hopSeconds == Catch::Approx (0.5).margin (0.03));
    REQUIRE (static_cast<double> (notes[2].firstFrame) * curve.hopSeconds == Catch::Approx (1.4).margin (0.04));
}

TEST_CASE ("Notenkorrektur: Quantisieren, Geradeziehen mit ausgenommenem Anfang, Kippen, Glätten", "[dsp][pitchedit]")
{
    // Eine Note von 1 s (200 Frames) um 59,7 mit Vibrato ±0,3; in Halbtönen von Hand gebaut.
    PitchCurve curve;
    curve.frequencyHz.resize (200);

    for (std::size_t i = 0; i < 200; ++i)
        curve.frequencyHz[i] = static_cast<float> (
            hzOf (59.7 + 0.3 * std::sin (2.0 * std::numbers::pi * 6.0 * static_cast<double> (i) * 0.005)));

    const std::array<Note, 1> notes { Note { 0, 200, 59.7f } };

    const auto result = [&] (const NoteEdit& edit)
    {
        const std::array<NoteEdit, 1> edits { edit };
        return correctedSemitones (curve, computeCorrection (curve, notes, edits));
    };

    // Ohne Einstellung: unverändert.
    const auto untouched = result ({});
    REQUIRE (untouched[37] == Catch::Approx (curve.semitones (37)).margin (0.001f));

    // Quantisieren: das Mittel rückt auf 60, das Vibrato bleibt.
    const auto quantized = result ({ .quantize = 1.0f });
    REQUIRE (quantized[37] - curve.semitones (37) == Catch::Approx (0.3f).margin (0.01f));

    // Halb quantisieren: halber Weg.
    REQUIRE (result ({ .quantize = 0.5f })[37] - curve.semitones (37) == Catch::Approx (0.15f).margin (0.01f));

    // Verschieben um zwei Halbtöne und quantisieren: 61,7 → 62.
    REQUIRE (result ({ .shiftSemitones = 2.0f, .quantize = 1.0f })[100] - curve.semitones (100) ==
             Catch::Approx (2.3f).margin (0.01f));

    // Ganz geradeziehen: überall genau 59,7.
    const auto straight = result ({ .straighten = 1.0f });
    for (const std::size_t frame : { std::size_t { 5 }, std::size_t { 60 }, std::size_t { 150 }, std::size_t { 195 } })
        REQUIRE (straight[frame] == Catch::Approx (59.7f).margin (0.01f));

    // Geradeziehen, Anfang (erstes Viertel) ausgenommen: Am Anfang bleibt die gesungene Kurve, hinten ist sie gerade.
    const auto keptStart = result ({ .straighten = 1.0f, .keepStart = 0.25f });
    REQUIRE (keptStart[2] == Catch::Approx (curve.semitones (2)).margin (0.02f));
    REQUIRE (keptStart[120] == Catch::Approx (59.7f).margin (0.01f));
    // Dazwischen ein weicher Übergang: bei der Hälfte des ausgenommenen Bereichs die halbe Abweichung.
    REQUIRE (keptStart[25] - 59.7f == Catch::Approx (0.5f * (curve.semitones (25) - 59.7f)).margin (0.03f));

    // Ende ausgenommen: spiegelbildlich.
    const auto keptEnd = result ({ .straighten = 1.0f, .keepEnd = 0.25f });
    REQUIRE (keptEnd[197] == Catch::Approx (curve.semitones (197)).margin (0.02f));
    REQUIRE (keptEnd[60] == Catch::Approx (59.7f).margin (0.01f));

    // Kippen: Anfang +40 Cent, läuft bis zum Ende auf 0 aus.
    const auto tilted = result ({ .tiltStartCents = 40.0f });
    REQUIRE (tilted[0] - curve.semitones (0) == Catch::Approx (0.40f).margin (0.01f));
    REQUIRE (tilted[100] - curve.semitones (100) == Catch::Approx (0.20f).margin (0.01f));
    REQUIRE (tilted[199] - curve.semitones (199) == Catch::Approx (0.0f).margin (0.01f));

    // Glätten über 400 ms (mehr als zwei Vibrato-Perioden): die Schwankung wird deutlich kleiner, das Mittel bleibt.
    const auto smoothed = result ({ .smoothMs = 400.0f });
    float largest = 0.0f;
    float sum = 0.0f;

    for (std::size_t frame = 50; frame < 150; ++frame)
    {
        largest = std::max (largest, std::abs (smoothed[frame] - 59.7f));
        sum += smoothed[frame];
    }

    REQUIRE (largest < 0.08f);
    REQUIRE (sum / 100.0f == Catch::Approx (59.7f).margin (0.02f));

    // Lautstärke und Formanten stehen je Frame in der Kurve.
    const std::array<NoteEdit, 1> extras { NoteEdit { .formantSemitones = 12.0f, .gainDb = -6.0f } };
    const auto correction = computeCorrection (curve, notes, extras);
    REQUIRE (correction.formantRatio[100] == Catch::Approx (2.0f));
    REQUIRE (correction.gain[100] == Catch::Approx (0.5012f).margin (0.001f));
}

TEST_CASE ("Notenkorrektur: die Korrektur gleitet über Notengrenzen statt zu springen", "[dsp][pitchedit]")
{
    // Zwei Noten ohne Pause: 57, dann 60. Nur die zweite wird um einen Halbton verschoben.
    PitchCurve curve;
    curve.frequencyHz.resize (200);

    for (std::size_t i = 0; i < 200; ++i)
        curve.frequencyHz[i] = static_cast<float> (hzOf (i < 100 ? 57.0 : 60.0));

    const std::array<Note, 2> notes { Note { 0, 100, 57.0f }, Note { 100, 200, 60.0f } };
    const std::array<NoteEdit, 2> edits { NoteEdit {}, NoteEdit { .shiftSemitones = 1.0f } };
    const auto correction = computeCorrection (curve, notes, edits, 0.04);

    const auto offset = [&correction] (std::size_t frame) { return 12.0f * std::log2 (correction.pitchRatio[frame]); };
    REQUIRE (offset (50) == Catch::Approx (0.0f).margin (0.001f));
    REQUIRE (offset (150) == Catch::Approx (1.0f).margin (0.001f));
    REQUIRE (offset (100) > 0.2f); // an der Grenze: unterwegs
    REQUIRE (offset (100) < 0.8f);

    for (std::size_t frame = 1; frame < 200; ++frame)
        REQUIRE (std::abs (offset (frame) - offset (frame - 1)) < 0.3f); // kein Sprung um den vollen Halbton
}

TEST_CASE ("PSOLA: ohne Korrektur das Original, mit Korrektur neue Tonhöhe bei gleicher Länge und Klangfarbe",
           "[dsp][pitchedit]")
{
    const auto voice = makeVoice (1.5, [] (double) { return 55.0; }); // G3, 196 Hz
    const PitchCurve curve = analysePitch (voice, sampleRate);
    const std::array<std::span<const float>, 1> channels { std::span<const float> (voice) };

    // Ohne Korrektur: das Original.
    const CorrectionCurve neutral { std::vector<float> (curve.size(), 1.0f),
                                    std::vector<float> (curve.size(), 1.0f),
                                    std::vector<float> (curve.size(), 1.0f) };
    const auto same = psolaShift (channels, sampleRate, curve, neutral);
    REQUIRE (same.channels[0].size() == voice.size());
    float largestError = 0.0f;

    for (std::size_t i = 4800; i < voice.size() - 4800; ++i)
        largestError = std::max (largestError, std::abs (same.channels[0][i] - voice[i]));

    REQUIRE (largestError < 0.002f); // Spitze des Signals rund 0,1

    // Die Marken liegen im Ton eine Periode auseinander (245 Samples bei 196 Hz).
    REQUIRE (same.marks.size() > 200);
    REQUIRE (static_cast<double> (same.marks[150] - same.marks[149]) ==
             Catch::Approx (sampleRate / 196.0).margin (3.0));

    // Stärke eines Formanten: Pegel der Teiltöne in seiner Umgebung.
    const auto bandLevel = [] (const std::vector<float>& signal, double centre, double fundamental)
    {
        const std::vector<float> middle (signal.begin() + 24000, signal.begin() + 48000);
        double sum = 0.0;

        for (int harmonic = 1; harmonic < 40; ++harmonic)
        {
            const double frequency = fundamental * harmonic;

            if (std::abs (frequency - centre) < 150.0)
            {
                const float magnitude = fk::tests::magnitudeAt (middle, frequency, sampleRate);
                sum += static_cast<double> (magnitude) * magnitude;
            }
        }

        return 10.0 * std::log10 (sum + 1e-12);
    };

    for (const float semitones : { 4.0f, -3.0f, 7.0f })
    {
        const float ratio = std::pow (2.0f, semitones / 12.0f);
        const CorrectionCurve shift { std::vector<float> (curve.size(), ratio),
                                      std::vector<float> (curve.size(), 1.0f),
                                      std::vector<float> (curve.size(), 1.0f) };
        const auto shifted = psolaShift (channels, sampleRate, curve, shift);
        const double fundamental = 196.0 * static_cast<double> (ratio);

        INFO (semitones << " Halbtöne");
        REQUIRE (shifted.channels[0].size() == voice.size());
        REQUIRE (std::abs (centsBetween (pitchOf (shifted.channels[0], 24000, 48000), fundamental)) < 12.0);

        // Klangfarbe: Der Formant bei 700 Hz bleibt bei 700 Hz. Bloßes Schneller-Abspielen würde ihn
        // mit der Tonhöhe verschieben (auf 880 Hz bei +4 Halbtönen); dort darf er nicht stärker sein als im Original.
        const double originalBalance =
            bandLevel (voice, 700.0, 196.0) - bandLevel (voice, 700.0 * static_cast<double> (ratio), 196.0);
        const double shiftedBalance = bandLevel (shifted.channels[0], 700.0, fundamental) -
                                      bandLevel (shifted.channels[0], 700.0 * static_cast<double> (ratio), fundamental);
        REQUIRE (shiftedBalance > originalBalance - 6.0);
        REQUIRE (fk::tests::rms (shifted.channels[0]) == Catch::Approx (fk::tests::rms (voice)).epsilon (0.35));
    }

    // Formanten verschieben ohne Tonhöhe: die Tonhöhe bleibt, die Klangfarbe wandert nach oben.
    const float formantRatio = std::pow (2.0f, 4.0f / 12.0f);
    const CorrectionCurve formants { std::vector<float> (curve.size(), 1.0f),
                                     std::vector<float> (curve.size(), formantRatio),
                                     std::vector<float> (curve.size(), 1.0f) };
    const auto coloured = psolaShift (channels, sampleRate, curve, formants);
    REQUIRE (std::abs (centsBetween (pitchOf (coloured.channels[0], 24000, 48000), 196.0)) < 12.0);
    const double before = bandLevel (voice, 880.0, 196.0) - bandLevel (voice, 700.0, 196.0);
    const double after =
        bandLevel (coloured.channels[0], 880.0, 196.0) - bandLevel (coloured.channels[0], 700.0, 196.0);
    REQUIRE (after > before + 4.0); // gemessen: +5,4 dB
}

TEST_CASE ("Vom Gesang zur Korrektur: ein zu tief gesungener Ton mit Vibrato wird gerade auf den Ton gesetzt",
           "[dsp][pitchedit]")
{
    // 30 Cent zu tiefes C4 mit Vibrato, eine Sekunde.
    const auto voice =
        makeVoice (1.2, [] (double t) { return 59.7 + 0.3 * std::sin (2.0 * std::numbers::pi * 5.5 * t); });
    const PitchCurve curve = analysePitch (voice, sampleRate);
    const auto notes = segmentNotes (curve);
    REQUIRE (notes.size() == 1);

    const std::array<NoteEdit, 1> edits { NoteEdit { .quantize = 1.0f, .straighten = 1.0f } };
    const auto correction = computeCorrection (curve, notes, edits);
    const std::array<std::span<const float>, 1> channels { std::span<const float> (voice) };
    const auto fixed = psolaShift (channels, sampleRate, curve, correction);

    // Das Ergebnis neu analysiert: überall nah an 60,0, das Vibrato ist weg.
    const PitchCurve after = analysePitch (fixed.channels[0], sampleRate);
    float largest = 0.0f;
    int counted = 0;

    for (std::size_t frame = 40; frame + 40 < after.size(); ++frame)
    {
        if (! after.isVoiced (frame))
            continue;

        largest = std::max (largest, std::abs (after.semitones (frame) - 60.0f));
        ++counted;
    }

    REQUIRE (counted > 100);
    REQUIRE (largest < 0.12f); // vorher bis 0,6 Halbtöne daneben
}
