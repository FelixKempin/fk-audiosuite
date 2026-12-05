#include "fk/services/ClipService.h"
#include "fk/services/TrackService.h"
#include "fk/services/WaveformService.h"
#include "fk/ui/FkLookAndFeel.h"
#include "fk/ui/SampleEditor.h"
#include "fk/ui/Theme.h"

#include <catch2/catch_test_macros.hpp>

#include "ManualShot.h"
#include "ProjectWindowScene.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

// Bilder für docs/manual/sample-editor.md. Ändern sich Leiste, Tooltips, Infozeile oder Aufteilung des
// Sample Editors, hier die Szenen anpassen und tools/manual.py shots laufen lassen (docs/manual/MAINTAINING.md).

using fk::tests::TestEnvironment;
using fk::tests::manual::boundsIn;
using fk::tests::manual::Callout;
using fk::tests::manual::calloutFor;
using fk::tests::manual::findByTooltip;
using fk::tests::manual::mouseEvent;
using fk::tests::manual::saveShot;
using fk::tests::manual::stripCallout;
using fk::tests::manual::writeHitsWav;

namespace
{
constexpr double clipSeconds = 4.0;

/// Wellenformfläche des Editors (unter Leiste und Lineal, über der Infozeile).
juce::Rectangle<int> waveformAreaOf (const fk::ui::SampleEditor& editor)
{
    return editor.getWaveformArea();
}

/// Die Infozeile: ein Label ohne Tooltip, daher über den Anfang ihres Textes gesucht.
juce::Label& findLabelStartingWith (juce::Component& root, const juce::String& start)
{
    juce::Label* found = nullptr;

    for (auto* child : root.getChildren())
        if (auto* label = dynamic_cast<juce::Label*> (child); label != nullptr && label->isVisible() && label->getText().startsWith (start))
        {
            found = label;
            break;
        }

    INFO ("Kein sichtbares Label mit Text \"" << start << "...\"");
    REQUIRE (found != nullptr);
    return *found;
}

/// Abschnitt per Maus wählen (Ziehen von fromSeconds bis toSeconds), bei ganz sichtbarem Clip.
void dragSelect (fk::ui::SampleEditor& editor, double fromSeconds, double toSeconds)
{
    const auto area = waveformAreaOf (editor);
    const auto xAt = [&area] (double seconds)
    { return static_cast<float> (area.getX() + static_cast<double> (area.getWidth()) * seconds / clipSeconds); };
    const auto y = static_cast<float> (area.getCentreY());
    const juce::Point<float> down { xAt (fromSeconds), y };
    const juce::Point<float> up { xAt (toSeconds), y };

    editor.mouseDown (mouseEvent (editor, down, down));
    editor.mouseDrag (mouseEvent (editor, up, down));
    editor.mouseUp (mouseEvent (editor, up, down));
}

/// Ein Projekt mit einer Audiospur "Guitar" und einem vier Sekunden langen Clip mit abklingenden
/// Schlägen alle halbe Sekunde, damit die Wellenform Form hat.
struct SampleEditorScene
{
    SampleEditorScene()
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        REQUIRE (env.projectService.createProject (env.tempFolder, "Manual").has_value());

        auto created = env.trackService.createAudioTrack ("Guitar", 1);
        REQUIRE (created.has_value());
        track = *created;

        const auto file = writeHitsWav (env.tempFolder.getChildFile ("Sources").getChildFile ("Guitar.wav"), clipSeconds, 0.5, 0.0, 110.0, 0.18);
        auto imported = env.clipService.importAudioFile (*track, file, 0.0);
        REQUIRE (imported.has_value());
        clipId = *imported;
    }

    ~SampleEditorScene() { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }

    void open (fk::ui::SampleEditor& editor)
    {
        editor.setSize (900, 290);
        editor.setClip (env.trackService.getTrackId (*track), clipId);
        TestEnvironment::pumpMessages (600); // Wellenform rechnet im Hintergrund
    }

    fk::ui::SampleEditor::Services services()
    {
        return { env.clipService, env.trackService, waveforms, audioEdit, env.timelineService, transport, preview };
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
} // namespace

TEST_CASE ("Handbuch: Sample Editor ohne Clip", "[manual]")
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");

    SampleEditorScene scene;
    fk::ui::SampleEditor editor (scene.services());
    editor.setSize (900, 290);
    TestEnvironment::pumpMessages (100);

    saveShot (editor, "sample-editor/empty");
}

TEST_CASE ("Handbuch: Sample Editor Überblick mit nummerierten Elementen", "[manual]")
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");

    SampleEditorScene scene;
    fk::ui::SampleEditor editor (scene.services());
    scene.open (editor);

    // Nummern wie in der Tabelle in sample-editor.md, Abschnitt "The editor at a glance".
    // FIX F-1106: Tooltips können sich ändern (Anfänge hier mitziehen)
    const std::array<const char*, 10> toolbar { "Silence:", "Amplify or attenuate", "Normalize:", "Fade in over",
                                                "Fade out over", "Reverse the section", "Invert phase", "Zoom in",
                                                "Zoom out", "Show the whole clip" };
    std::vector<Callout> callouts;

    for (std::size_t i = 0; i < toolbar.size(); ++i)
        callouts.push_back (calloutFor (static_cast<int> (i) + 1, editor, findByTooltip (editor, toolbar[i]), Callout::Placement::above));

    const auto area = waveformAreaOf (editor);
    callouts.push_back ({ 11, area.withTrimmedBottom (18), Callout::Placement::inside });
    callouts.push_back (stripCallout (12, area.withTrimmedTop (area.getHeight() - 16)));
    callouts.push_back (stripCallout (13, boundsIn (editor, findLabelStartingWith (editor, "Guitar"))));

    callouts.push_back (stripCallout (15, boundsIn (editor, findByTooltip (editor, "Bars and project time"))));

    // 14 = die drei Ansichten (Edit, Warp, Pitch) als ein Block.
    const auto views = boundsIn (editor, findByTooltip (editor, "Edit the material")).getUnion (boundsIn (editor, findByTooltip (editor, "Pitch: correct")));
    callouts.push_back ({ 14, views, Callout::Placement::above });

    saveShot (editor, "sample-editor/overview", callouts);
}

TEST_CASE ("Handbuch: Sample Editor Auswahl", "[manual]")
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");

    SampleEditorScene scene;
    fk::ui::SampleEditor editor (scene.services());
    scene.open (editor);
    dragSelect (editor, 1.0, 2.0);
    TestEnvironment::pumpMessages (100);

    // 1 = gewählter Abschnitt (1 s bis 2 s), 2 = Infozeile mit "Selection ... to ...".
    const auto area = waveformAreaOf (editor);
    const auto x1 = area.getX() + area.getWidth() / 4;
    const auto x2 = area.getX() + area.getWidth() / 2;
    saveShot (editor,
              "sample-editor/selection",
              { { 1, juce::Rectangle<int> (x1, area.getY(), x2 - x1, area.getHeight()), Callout::Placement::inside },
                stripCallout (2, boundsIn (editor, findLabelStartingWith (editor, "Guitar"))) });
}

TEST_CASE ("Handbuch: Sample Editor nach Silence auf dem Abschnitt", "[manual]")
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");

    SampleEditorScene scene;
    fk::ui::SampleEditor editor (scene.services());
    scene.open (editor);
    dragSelect (editor, 1.0, 2.0);

    // Wie ein Klick auf den Button, aber synchron (triggerClick liefe über die Nachrichtenschleife).
    auto* silence = dynamic_cast<juce::Button*> (&findByTooltip (editor, "Silence:"));
    REQUIRE (silence != nullptr);
    REQUIRE (silence->onClick != nullptr);
    silence->onClick();
    TestEnvironment::pumpMessages (600); // neue Datei: Wellenform neu rechnen

    // Die Infozeile zeigt den Namen der neuen Datei ("Guitar Stille.wav").
    // FIX F-306
    saveShot (editor, "sample-editor/processed");
}

TEST_CASE ("Handbuch: Sample Editor bei rückwärts laufendem Clip", "[manual]")
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");

    SampleEditorScene scene;
    REQUIRE (scene.env.clipService.setClipsReversed ({ scene.clipId }, true).has_value());
    fk::ui::SampleEditor editor (scene.services());
    scene.open (editor);

    // FIX F-1107: ein rückwärts laufender Clip wird vorwärts gezeichnet
    saveShot (editor, "sample-editor/locked");
}

TEST_CASE ("Handbuch: Sample Editor Warp mit Einschwingern und einem Marker", "[manual]")
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");

    SampleEditorScene scene;
    fk::ui::SampleEditor editor (scene.services());
    scene.open (editor);
    editor.setMode (fk::ui::SampleEditor::Mode::warp);

    // Einschwinger zeigen (wie ein Klick auf "Find attacks"), dann den Schlag bei 2,0 s um 0,15 s
    // später heften, mit Markern links und rechts davon, damit nur dieses Stück sich ändert.
    auto* find = dynamic_cast<juce::Button*> (&findByTooltip (editor, "Show the attacks"));
    REQUIRE (find != nullptr);
    REQUIRE (find->onClick != nullptr);
    find->onClick();
    REQUIRE (scene.audioEdit.setWarpMarkers (scene.clipId, { { 1.5, 1.5 }, { 2.0, 2.15 }, { 2.5, 2.5 }, { clipSeconds, clipSeconds } }).has_value());
    TestEnvironment::pumpMessages (300);
    REQUIRE (editor.getNumWarpMarkers() == 3);

    // Nummern wie in der Tabelle in sample-editor.md, Abschnitt "Warp".
    const std::array<const char*, 6> row { "Show the attacks", "How quiet an attack", "Grid for quantizing",
                                           "100 % puts every attack", "Put a marker on every attack", "Remove all markers" };
    std::vector<Callout> callouts;

    for (std::size_t i = 0; i < row.size(); ++i)
        callouts.push_back (calloutFor (static_cast<int> (i) + 1, editor, findByTooltip (editor, row[i]), Callout::Placement::above));

    const auto area = editor.getWaveformArea();
    callouts.push_back ({ 7, juce::Rectangle<int> (editor.getWarpMarkerX (1) - 10, area.getY(), 20, area.getHeight() - 18), Callout::Placement::inside });
    saveShot (editor, "sample-editor/warp", callouts);
}

TEST_CASE ("Handbuch: Sample Editor Tonhöhe mit Noten", "[manual]")
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");

    SampleEditorScene scene;

    // Eine "gesungene" Linie: vier Töne mit Obertönen, der zweite etwas zu tief, der dritte mit Vibrato.
    const auto file = scene.env.tempFolder.getChildFile ("Sources").getChildFile ("Vocal.wav");
    {
        constexpr double sampleRate = 48000.0;
        constexpr double pi = 3.14159265358979323846;
        juce::AudioBuffer<float> buffer (1, static_cast<int> (sampleRate * clipSeconds));
        buffer.clear();
        struct Tone
        {
            double from, to, midi, vibratoCents;
        };

        for (const auto& tone : { Tone { 0.15, 0.95, 57.0, 0.0 }, Tone { 1.05, 1.85, 58.65, 0.0 }, Tone { 1.95, 3.0, 61.0, 35.0 }, Tone { 3.1, 3.85, 59.0, 0.0 } })
        {
            const int first = static_cast<int> (tone.from * sampleRate);
            const int count = static_cast<int> ((tone.to - tone.from) * sampleRate);
            double phase = 0.0;

            for (int i = 0; i < count; ++i)
            {
                const double t = i / sampleRate;
                const double cents = tone.vibratoCents * std::sin (2.0 * pi * 5.5 * t) * std::min (1.0, t / 0.3);
                const double hz = 440.0 * std::pow (2.0, (tone.midi - 69.0 + cents / 100.0) / 12.0);
                phase += 2.0 * pi * hz / sampleRate;
                const double fade = std::min ({ 1.0, t / 0.02, (count - i) / sampleRate / 0.05 });
                double value = 0.0;

                for (int harmonic = 1; harmonic <= 5; ++harmonic)
                    value += std::sin (phase * harmonic) / harmonic;

                buffer.setSample (0, first + i, static_cast<float> (0.3 * fade * value));
            }
        }

        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
        auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (sampleRate).withNumChannels (1).withBitsPerSample (24));
        REQUIRE (writer != nullptr);
        REQUIRE (writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()));
    }

    auto created = scene.env.trackService.createAudioTrack ("Vocal", 1);
    REQUIRE (created.has_value());
    auto imported = scene.env.clipService.importAudioFile (**created, file, 0.0);
    REQUIRE (imported.has_value());

    fk::ui::SampleEditor editor (scene.services());
    editor.setSize (900, 340);
    editor.setClip (scene.env.trackService.getTrackId (**created), *imported);
    editor.setMode (fk::ui::SampleEditor::Mode::pitch);
    TestEnvironment::pumpMessages (600);
    REQUIRE (editor.getNumNotes() == 4);

    // Die zweite Note (zu tief) auf den Halbton, die dritte (Vibrato) beruhigt, Anfang ausgenommen.
    auto edits = *scene.audioEdit.getPitchEdits (*imported);
    edits[1].quantize = 1.0f;
    edits[2].straighten = 0.6f;
    edits[2].keepStart = 0.2f;
    REQUIRE (scene.audioEdit.applyPitchEdits (*imported, edits).has_value());
    TestEnvironment::pumpMessages (600);

    // Die dritte Note wählen: Die Regler zeigen ihre Werte.
    const auto note = editor.getNoteBounds (2).getCentre().toFloat();
    editor.mouseDown (mouseEvent (editor, note, note));
    editor.mouseUp (mouseEvent (editor, note, note));

    // Nummern wie in der Tabelle in sample-editor.md, Abschnitt "Pitch".
    const std::array<const char*, 10> row { "Pull the note", "Flatten the curve", "Part of the note at the start", "Part of the note at the end",
                                            "Raise or lower the start", "Raise or lower the end", "Smooth fast wobble", "Shift the formants",
                                            "Volume of the note", "Put the selected notes back" };
    std::vector<Callout> callouts;

    for (std::size_t i = 0; i < row.size(); ++i)
        callouts.push_back (calloutFor (static_cast<int> (i) + 1, editor, findByTooltip (editor, row[i]), Callout::Placement::above));

    const auto area = editor.getWaveformArea();
    callouts.push_back ({ 11, juce::Rectangle<int> (area.getX() - 40, area.getY(), 40, area.getHeight()), Callout::Placement::inside });
    callouts.push_back ({ 12, area.withTrimmedBottom (18), Callout::Placement::inside });
    saveShot (editor, "sample-editor/pitch", callouts);
}
