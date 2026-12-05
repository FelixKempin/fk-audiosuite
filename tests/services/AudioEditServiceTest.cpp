#include "fk/services/AudioEditService.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <random>

#include "TestEnvironment.h"

using fk::tests::TestEnvironment;

namespace
{
constexpr double sampleRate = 48000.0;

juce::File writeWav (TestEnvironment& env, const juce::String& name, const juce::AudioBuffer<float>& buffer)
{
    const auto file = env.tempFolder.getChildFile (name + ".wav");
    file.getParentDirectory().createDirectory();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
    auto writer = format.createWriterFor (stream,
                                          juce::AudioFormatWriterOptions {}
                                              .withSampleRate (sampleRate)
                                              .withNumChannels (buffer.getNumChannels())
                                              .withBitsPerSample (24));
    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    return file;
}

/// Schläge (kurzes Rauschen) an den gegebenen Zeiten.
juce::File
createHitsWav (TestEnvironment& env, const juce::String& name, const std::vector<double>& times, double seconds)
{
    juce::AudioBuffer<float> buffer (1, static_cast<int> (seconds * sampleRate));
    buffer.clear();
    std::mt19937 random (1);
    std::uniform_real_distribution<float> noise (-1.0f, 1.0f);

    for (const double time : times)
        for (int i = 0; i < 2000 && static_cast<int> (time * sampleRate) + i < buffer.getNumSamples(); ++i)
            buffer.setSample (0,
                              static_cast<int> (time * sampleRate) + i,
                              0.8f * noise (random) * std::exp (-static_cast<float> (i) / 300.0f));

    return writeWav (env, name, buffer);
}

/// Zwei gesungene Töne (Stoßfolge durch zwei Formanten): 30 Cent zu tiefes C4, dann E4.
juce::File createVoiceWav (TestEnvironment& env, const juce::String& name)
{
    juce::AudioBuffer<float> buffer (2, static_cast<int> (2.0 * sampleRate));
    buffer.clear();
    double phase = 0.0;
    double y1 = 0.0;
    double y2 = 0.0;
    const double radius = std::exp (-std::numbers::pi * 90.0 / sampleRate);
    const double a1 = 2.0 * radius * std::cos (2.0 * std::numbers::pi * 700.0 / sampleRate);
    const double a2 = -radius * radius;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const double semitones = i < static_cast<int> (sampleRate) ? 59.7 : 64.0;
        phase += 440.0 * std::pow (2.0, (semitones - 69.0) / 12.0) / sampleRate;
        double pulse = 0.0;

        if (phase >= 1.0)
        {
            phase -= 1.0;
            pulse = 1.0;
        }

        const double y = pulse + a1 * y1 + a2 * y2;
        y2 = y1;
        y1 = y;
        buffer.setSample (0, i, static_cast<float> (0.05 * y));
        buffer.setSample (1, i, static_cast<float> (0.04 * y));
    }

    return writeWav (env, name, buffer);
}
} // namespace

TEST_CASE ("AudioEditService: Einschwinger, Warp-Marker setzen und entfernen, Audio quantisieren",
           "[services][audioedit]")
{
    TestEnvironment env;
    fk::services::AudioEditService audioEdit (env.projectService);
    REQUIRE (env.projectService.createProject (env.tempFolder, "Warp").has_value());
    auto* track = *env.trackService.createAudioTrack ("Drums", 1);

    // Schläge leicht neben einem Raster von 0,5 s.
    const auto clipId =
        *env.clipService.importAudioFile (*track, createHitsWav (env, "hits", { 0.53, 0.96, 1.52, 2.04 }, 3.0), 0.0);

    const auto onsets = audioEdit.detectOnsets (clipId);
    REQUIRE (onsets.has_value());
    REQUIRE (onsets->size() == 4);
    REQUIRE ((*onsets)[0] == Catch::Approx (0.53).margin (0.006));
    REQUIRE ((*onsets)[3] == Catch::Approx (2.04).margin (0.006));

    // Ohne Marker: nichts.
    REQUIRE (audioEdit.getWarpMarkers (clipId)->empty());

    // Ein Marker von Hand: die Stelle 1,5 s soll bei 1,8 s erklingen.
    REQUIRE (audioEdit.setWarpMarkers (clipId, { { 1.5, 1.8 } }).has_value());
    auto markers = audioEdit.getWarpMarkers (clipId);
    REQUIRE (markers->size() == 1);
    REQUIRE ((*markers)[0].sourceSeconds == Catch::Approx (1.5));
    REQUIRE ((*markers)[0].warpedSeconds == Catch::Approx (1.8));

    // Ungültige Marker werden abgelehnt, die alten bleiben.
    REQUIRE_FALSE (audioEdit.setWarpMarkers (clipId, { { 0.2, 2.5 } }).has_value());
    REQUIRE (audioEdit.getWarpMarkers (clipId)->size() == 1);

    // Rückgängig: wieder ohne Marker.
    env.projectService.undo();
    TestEnvironment::pumpMessages (50);
    REQUIRE (audioEdit.getWarpMarkers (clipId)->empty());

    // Quantisieren aufs Raster 0,5 s: vier Schläge plus das feste Ende.
    const auto count = audioEdit.quantizeAudio (clipId, 0.5);
    REQUIRE (count.has_value());
    REQUIRE (*count == 5);
    markers = audioEdit.getWarpMarkers (clipId);
    REQUIRE (markers->size() == 4);
    REQUIRE ((*markers)[0].warpedSeconds == Catch::Approx (0.5).margin (0.001));
    REQUIRE ((*markers)[1].warpedSeconds == Catch::Approx (1.0).margin (0.001));
    REQUIRE ((*markers)[2].warpedSeconds == Catch::Approx (1.5).margin (0.001));
    REQUIRE ((*markers)[3].warpedSeconds == Catch::Approx (2.0).margin (0.001));

    REQUIRE (audioEdit.clearWarp (clipId).has_value());
    REQUIRE (audioEdit.getWarpMarkers (clipId)->empty());

    // Kein Audio-Clip: Fehler statt Absturz.
    REQUIRE_FALSE (audioEdit.detectOnsets ("gibt-es-nicht").has_value());
    REQUIRE_FALSE (audioEdit.quantizeAudio (clipId, 0.0).has_value());
}

TEST_CASE ("AudioEditService: Noten erkennen, Tonhöhe bearbeiten, wieder ändern und zurücknehmen",
           "[services][audioedit]")
{
    TestEnvironment env;
    fk::services::AudioEditService audioEdit (env.projectService);
    REQUIRE (env.projectService.createProject (env.tempFolder, "Tonhoehe").has_value());
    auto* track = *env.trackService.createAudioTrack ("Gesang", 2);
    const auto clipId = *env.clipService.importAudioFile (*track, createVoiceWav (env, "stimme"), 0.0);
    const auto originalFile = audioEdit.getOriginalFile (clipId);
    REQUIRE (originalFile.existsAsFile());

    const auto analysis = audioEdit.analysePitch (clipId);
    REQUIRE (analysis.has_value());
    REQUIRE ((*analysis)->notes.size() == 2);
    REQUIRE ((*analysis)->notes[0].centreSemitones == Catch::Approx (59.7f).margin (0.15f));
    REQUIRE ((*analysis)->notes[1].centreSemitones == Catch::Approx (64.0f).margin (0.15f));
    REQUIRE ((*analysis)->lengthSeconds == Catch::Approx (2.0).margin (0.01));

    // Dieselbe Datei noch einmal: aus dem Zwischenspeicher (dasselbe Objekt).
    REQUIRE (audioEdit.analysePitch (clipId)->get() == analysis->get());

    // Ohne Bearbeitung: zwei neutrale Einstellungen.
    auto edits = *audioEdit.getPitchEdits (clipId);
    REQUIRE (edits.size() == 2);
    REQUIRE (edits[0].quantize == 0.0f);

    // Erste Note auf den Ton ziehen und geradeziehen, den Anfang ausnehmen.
    edits[0].quantize = 1.0f;
    edits[0].straighten = 0.8f;
    edits[0].keepStart = 0.2f;
    REQUIRE (audioEdit.applyPitchEdits (clipId, edits).has_value());
    TestEnvironment::pumpMessages (50);

    const auto clipAfter = env.trackService.getClips (*track).front();
    REQUIRE (clipAfter.lengthSeconds == Catch::Approx (2.0).margin (0.01)); // Länge und Lage unverändert
    REQUIRE (audioEdit.getOriginalFile (clipId) == originalFile);           // das Original bleibt bekannt
    REQUIRE (env.tempFolder.getChildFile ("Tonhoehe")
                 .getChildFile ("Audio")
                 .findChildFiles (juce::File::findFiles, false, "* Tonhoehe*.wav")
                 .size() == 1);

    // Die Einstellungen stehen im Clip.
    const auto stored = *audioEdit.getPitchEdits (clipId);
    REQUIRE (stored[0].quantize == Catch::Approx (1.0f));
    REQUIRE (stored[0].straighten == Catch::Approx (0.8f));
    REQUIRE (stored[0].keepStart == Catch::Approx (0.2f));
    REQUIRE (stored[1].quantize == 0.0f);

    // Die Analyse zeigt weiter das Original (59,7), nicht das Ergebnis: Bearbeitung stapelt sich nicht.
    REQUIRE ((*audioEdit.analysePitch (clipId))->notes[0].centreSemitones == Catch::Approx (59.7f).margin (0.15f));

    // Noch einmal ändern: wieder vom Original aus, eine zweite Datei.
    edits[1].shiftSemitones = -2.0f;
    REQUIRE (audioEdit.applyPitchEdits (clipId, edits).has_value());
    REQUIRE ((*audioEdit.getPitchEdits (clipId))[1].shiftSemitones == Catch::Approx (-2.0f));
    REQUIRE (audioEdit.getOriginalFile (clipId) == originalFile);

    // Rückgängig: der Stand nach der ersten Bearbeitung.
    env.projectService.undo();
    TestEnvironment::pumpMessages (50);
    REQUIRE ((*audioEdit.getPitchEdits (clipId))[1].shiftSemitones == 0.0f);
    REQUIRE ((*audioEdit.getPitchEdits (clipId))[0].quantize == Catch::Approx (1.0f));

    // Alles neutral: der Clip zeigt wieder auf das Original, die Einstellungen sind weg.
    REQUIRE (audioEdit.applyPitchEdits (clipId, std::vector<fk::dsp::pitch::NoteEdit> (2)).has_value());
    REQUIRE ((*audioEdit.getPitchEdits (clipId))[0].quantize == 0.0f);
    REQUIRE (audioEdit.getOriginalFile (clipId) == originalFile);

    // Stille hat keine Noten: verständlicher Fehler.
    const auto silent = *env.clipService.importAudioFile (*track, env.createSilentWav ("still", 2.0), 10.0);
    REQUIRE ((*audioEdit.analysePitch (silent))->notes.empty());
    REQUIRE_FALSE (audioEdit.applyPitchEdits (silent, { fk::dsp::pitch::NoteEdit { .quantize = 1.0f } }).has_value());
}
