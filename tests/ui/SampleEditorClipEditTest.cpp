#include "fk/services/AudioEditService.h"
#include "fk/services/WaveformService.h"
#include "fk/ui/FkLookAndFeel.h"
#include "fk/ui/SampleEditor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>

#include "../services/TestEnvironment.h"

using fk::tests::TestEnvironment;

namespace
{
/// Ein Projekt mit einer "gesungenen" Aufnahme: zwei Töne mit Obertönen und kurzer Pause dazwischen,
/// A3 (220 Hz) und ein um 30 Cent zu tiefes C4.
struct ClipEditScene
{
    ClipEditScene()
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        REQUIRE (env.projectService.createProject (env.tempFolder, "Clipbearbeitung").has_value());
        track = *env.trackService.createAudioTrack ("Stimme", 1);

        constexpr double sampleRate = 48000.0;
        juce::AudioBuffer<float> buffer (1, static_cast<int> (sampleRate * 3.0));
        buffer.clear();
        const auto tone = [&] (double fromSeconds, double toSeconds, double hz)
        {
            const int first = static_cast<int> (fromSeconds * sampleRate);
            const int count = static_cast<int> ((toSeconds - fromSeconds) * sampleRate);

            for (int i = 0; i < count; ++i)
            {
                const double t = i / sampleRate;
                const double fade = std::min ({ 1.0, t / 0.01, (count - i) / sampleRate / 0.03 });
                double value = 0.0;

                for (int harmonic = 1; harmonic <= 5; ++harmonic)
                    value += std::sin (2.0 * std::numbers::pi * hz * harmonic * t) / harmonic;

                buffer.setSample (0, first + i, static_cast<float> (0.3 * fade * value));
            }
        };
        tone (0.2, 1.3, 220.0);
        tone (1.5, 2.8, 261.626 * std::pow (2.0, -30.0 / 1200.0));

        const auto file = env.tempFolder.getChildFile ("stimme.wav");
        {
            juce::WavAudioFormat format;
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
            auto writer = format.createWriterFor (stream,
                                                  juce::AudioFormatWriterOptions {}
                                                      .withSampleRate (sampleRate)
                                                      .withNumChannels (1)
                                                      .withBitsPerSample (24));
            REQUIRE (writer != nullptr);
            REQUIRE (writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()));
        }

        clipId = *env.clipService.importAudioFile (*track, file, 0.0);
    }

    ~ClipEditScene() { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }

    fk::ui::SampleEditor::Services services()
    {
        return { env.clipService, env.trackService, waveforms, audioEdit, env.timelineService, transport, preview };
    }

    void open (fk::ui::SampleEditor& editor, fk::ui::SampleEditor::Mode mode)
    {
        editor.setSize (1300, 420);
        editor.setClip (env.trackService.getTrackId (*track), clipId);
        editor.setMode (mode);
        TestEnvironment::pumpMessages (600); // Wellenform rechnet im Hintergrund
    }

    /// Schnappschuss, wenn FK_UI_SNAPSHOT_DIR gesetzt ist.
    static void snapshot (fk::ui::SampleEditor& editor, const juce::String& name)
    {
        const auto directory = juce::SystemStats::getEnvironmentVariable ("FK_UI_SNAPSHOT_DIR", {});

        if (directory.isEmpty())
            return;

        const juce::File folder (directory);
        REQUIRE (folder.createDirectory());
        const auto target = folder.getChildFile (name + ".png");
        target.deleteFile();
        juce::FileOutputStream stream (target);
        REQUIRE (juce::PNGImageFormat().writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds()),
                                                            stream));
    }

    TestEnvironment env;
    fk::ui::FkLookAndFeel lookAndFeel;
    fk::services::WaveformService waveforms { env.projectService };
    fk::services::AudioEditService audioEdit { env.projectService };
    fk::services::TransportService transport { env.projectService };
    fk::services::PreviewService preview { env.engineContext };
    fk::services::TrackHandle* track = nullptr;
    juce::String clipId;
};

juce::MouseEvent
mouseAt (juce::Component& component, juce::Point<float> position, juce::Point<float> down, int clicks = 1)
{
    return { juce::Desktop::getInstance().getMainMouseSource(),
             position,
             juce::ModifierKeys::leftButtonModifier,
             0,
             0,
             0,
             0,
             0,
             &component,
             &component,
             juce::Time::getCurrentTime(),
             down,
             juce::Time::getCurrentTime(),
             clicks,
             position != down };
}

void drag (fk::ui::SampleEditor& editor, juce::Point<float> from, juce::Point<float> to)
{
    editor.mouseDown (mouseAt (editor, from, from));
    editor.mouseDrag (mouseAt (editor, to, from));
    editor.mouseUp (mouseAt (editor, to, from));
}

void doubleClick (fk::ui::SampleEditor& editor, juce::Point<float> at)
{
    editor.mouseDown (mouseAt (editor, at, at));
    editor.mouseUp (mouseAt (editor, at, at));
    editor.mouseDown (mouseAt (editor, at, at, 2));
    editor.mouseDoubleClick (mouseAt (editor, at, at, 2));
    editor.mouseUp (mouseAt (editor, at, at, 2));
}
} // namespace

TEST_CASE ("SampleEditor Warp: Doppelklick setzt einen Marker, Ziehen verschiebt ihn, Doppelklick entfernt ihn",
           "[ui][sampleeditor]")
{
    ClipEditScene scene;
    fk::ui::SampleEditor editor (scene.services());
    scene.open (editor, fk::ui::SampleEditor::Mode::warp);

    const auto area = editor.getWaveformArea();
    const auto y = static_cast<float> (area.getCentreY());
    const auto middle = static_cast<float> (area.getCentreX());

    // Doppelklick in der Mitte: Marker bei 1,5 s, der Klang bleibt (Quelle = Ziel).
    doubleClick (editor, { middle, y });
    auto markers = *scene.audioEdit.getWarpMarkers (scene.clipId);
    REQUIRE (markers.size() == 1);
    CHECK (markers[0].sourceSeconds == Catch::Approx (1.5).margin (0.01));
    CHECK (markers[0].warpedSeconds == Catch::Approx (markers[0].sourceSeconds).margin (1.0e-6));
    REQUIRE (editor.getNumWarpMarkers() == 1);
    CHECK (std::abs (editor.getWarpMarkerX (0) - area.getCentreX()) <= 1);

    // Um ein Zehntel der Breite nach rechts ziehen: 0,3 s später.
    const auto tenth = static_cast<float> (area.getWidth()) / 10.0f;
    drag (editor, { middle, y }, { middle + tenth, y });
    markers = *scene.audioEdit.getWarpMarkers (scene.clipId);
    REQUIRE (markers.size() == 1);
    CHECK (markers[0].sourceSeconds == Catch::Approx (1.5).margin (0.01));
    CHECK (markers[0].warpedSeconds == Catch::Approx (1.8).margin (0.01));

    // Weiter als erlaubt geht nicht: Das Stück bis zum Ende (1,5 s) lässt sich höchstens auf ein
    // Viertel stauchen, der Marker bleibt bei 3 - 1,5 / 4 = 2,625 s stehen.
    drag (editor,
          { static_cast<float> (editor.getWarpMarkerX (0)), y },
          { static_cast<float> (area.getRight()) + 200.0f, y });
    CHECK ((*scene.audioEdit.getWarpMarkers (scene.clipId))[0].warpedSeconds == Catch::Approx (2.625).margin (0.01));

    scene.snapshot (editor, "SampleEditorWarp");

    // Doppelklick auf den Marker entfernt ihn, der Clip ist wieder unverbogen.
    doubleClick (editor, { static_cast<float> (editor.getWarpMarkerX (0)), y });
    CHECK (scene.audioEdit.getWarpMarkers (scene.clipId)->empty());
    CHECK (editor.getNumWarpMarkers() == 0);

    // Undo holt den Marker zurück, und die Ansicht zeigt ihn wieder.
    scene.env.projectService.undo();
    TestEnvironment::pumpMessages (100);
    CHECK (editor.getNumWarpMarkers() == 1);
}

TEST_CASE ("SampleEditor Tonhöhe: Noten erscheinen, Ziehen verschiebt, Doppelklick zieht auf den Halbton",
           "[ui][sampleeditor]")
{
    ClipEditScene scene;
    fk::ui::SampleEditor editor (scene.services());
    scene.open (editor, fk::ui::SampleEditor::Mode::pitch);

    REQUIRE (editor.getNumNotes() == 2);
    const auto first = editor.getNoteBounds (0);
    const auto second = editor.getNoteBounds (1);
    CHECK (first.getHeight() > 4);
    CHECK (second.getY() < first.getY()); // das C4 liegt über dem A3
    const auto originalFile = scene.audioEdit.getOriginalFile (scene.clipId);

    // Die erste Note zwei Zeilen hochziehen: zwei Halbtöne.
    const auto centre = first.getCentre().toFloat();
    drag (editor, centre, { centre.x, centre.y - 2.0f * static_cast<float> (first.getHeight()) });
    auto edits = *scene.audioEdit.getPitchEdits (scene.clipId);
    REQUIRE (edits.size() == 2);
    CHECK (edits[0].shiftSemitones == Catch::Approx (2.0f));
    CHECK (edits[1].shiftSemitones == 0.0f);

    // Der Clip spielt jetzt die gerechnete Datei, das Original bleibt bekannt.
    TestEnvironment::pumpMessages (100);
    const auto clips = scene.env.trackService.getClips (*scene.track);
    REQUIRE (clips.size() == 1);
    CHECK (clips[0].audioFile != originalFile);
    CHECK (scene.audioEdit.getOriginalFile (scene.clipId) == originalFile);

    // Der Balken liegt jetzt zwei Zeilen höher.
    CHECK (editor.getNoteBounds (0).getCentreY() ==
           Catch::Approx (first.getCentreY() - 2 * first.getHeight()).margin (3));

    // Doppelklick auf die zweite Note: genau auf den Halbton.
    doubleClick (editor, editor.getNoteBounds (1).getCentre().toFloat());
    edits = *scene.audioEdit.getPitchEdits (scene.clipId);
    CHECK (edits[1].quantize == Catch::Approx (1.0f));
    CHECK (edits[0].quantize == 0.0f); // nur die angeklickte Note war gewählt

    TestEnvironment::pumpMessages (300);
    scene.snapshot (editor, "SampleEditorPitch");

    // Eine Materialbearbeitung backt die Tonhöhe ein: Danach gibt es kein altes Original mehr.
    REQUIRE (scene.env.clipService
                 .processAudio ({ scene.clipId }, fk::services::ClipService::AudioProcess::normalize, {}, 0.0f)
                 .has_value());
    TestEnvironment::pumpMessages (700);
    const auto baked = scene.env.trackService.getClips (*scene.track)[0].audioFile;
    CHECK (scene.audioEdit.getOriginalFile (scene.clipId) == baked);

    // Keine Datei verschwindet: Die Engine räumte früher die vorherige Datei eines Clips weg
    // (ProjectService::setEdit, Temp-Verzeichnis). Undo braucht sie alle.
    CHECK (originalFile.existsAsFile());
    scene.env.projectService.undo();
    TestEnvironment::pumpMessages (700);
    CHECK (scene.env.trackService.getClips (*scene.track)[0].audioFile.existsAsFile());
    CHECK (scene.audioEdit.getOriginalFile (scene.clipId) == originalFile);
}

TEST_CASE ("SampleEditor: verbogene Clips lassen sich nicht im Material bearbeiten", "[ui][sampleeditor]")
{
    ClipEditScene scene;
    REQUIRE (scene.audioEdit.setWarpMarkers (scene.clipId, { { 1.0, 1.2 } }).has_value());
    const auto result = scene.env.clipService.processAudio (
        { scene.clipId }, fk::services::ClipService::AudioProcess::normalize, {}, 0.0f);
    CHECK_FALSE (result.has_value());
}
