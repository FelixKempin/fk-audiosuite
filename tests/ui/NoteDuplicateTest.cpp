#include "fk/services/MidiClipService.h"
#include "fk/services/MidiControllerService.h"
#include "fk/services/NotePreviewService.h"
#include "fk/services/PluginService.h"
#include "fk/services/SignatureService.h"
#include "fk/services/TransportService.h"
#include "fk/ui/KeyEditor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "../services/TestEnvironment.h"
#include "UiTestSupport.h"

using fk::services::EditableNote;
using fk::tests::TestEnvironment;
namespace uitest = fk::tests::ui;

namespace
{
/// Mitte des Notenbalkens im Raster (Zeilen 12 px hoch, oberste Zeile = Note 127).
juce::Point<int> centreOf (const fk::ui::NoteGrid& grid, const EditableNote& note)
{
    const auto x = (note.startBeats + note.lengthBeats * 0.5) * grid.getPixelsPerBeat();
    const auto y = (fk::ui::NoteGrid::numNotes - 1 - note.noteNumber) * fk::ui::NoteGrid::rowHeight +
                   fk::ui::NoteGrid::rowHeight / 2;
    return { static_cast<int> (x), y };
}

/// Gibt es eine Note mit dieser Tonhöhe an diesem Anfang?
const EditableNote* findNote (const std::vector<EditableNote>& notes, int noteNumber, double startBeats)
{
    const auto found = std::ranges::find_if (notes,
                                             [&] (const EditableNote& note) {
                                                 return note.noteNumber == noteNumber &&
                                                        std::abs (note.startBeats - startBeats) < 1.0e-6;
                                             });
    return found != notes.end() ? &*found : nullptr;
}

const juce::KeyPress duplicateKey ('d', juce::ModifierKeys::ctrlModifier, 0);
} // namespace

TEST_CASE ("Key Editor: Strg+D und der Button duplizieren die Auswahl direkt dahinter, mit Undo", "[ui][keyeditor]")
{
    TestEnvironment env;
    env.engineContext.registerInternalPlugins();
    fk::services::PluginService plugins { env.engineContext, env.projectService };
    fk::services::MidiClipService midiClips { env.projectService };
    fk::services::MidiControllerService controllers { env.projectService };
    fk::services::NotePreviewService preview { env.projectService };
    fk::services::TransportService transport { env.projectService };
    fk::services::SignatureService signature { env.projectService };
    REQUIRE (env.projectService.createProject (env.tempFolder, "Duplizieren").has_value());

    auto* track = *env.trackService.createInstrumentTrack ("Synth", TestEnvironment::synthId (plugins));
    const auto clipId = *midiClips.createEmptyClip (*track, 0.0, 8.0);
    REQUIRE (midiClips.addNote (clipId, 60, 0.0, 0.5, 100).has_value());
    REQUIRE (midiClips.addNote (clipId, 64, 0.5, 0.25, 80).has_value());
    REQUIRE (midiClips.addNote (clipId, 67, 6.0, 0.4, 90).has_value());

    fk::ui::KeyEditor editor ({ midiClips, controllers, preview, transport, env.timelineService, signature });
    editor.setSize (1200, 700);
    editor.addToDesktop (0); // der Klick ins Raster holt den Tastaturfokus, das braucht ein sichtbares Fenster
    editor.setVisible (true);
    editor.setClip (clipId);
    auto& grid = editor.getNoteGrid();
    grid.setTool (fk::ui::Tool::select);
    grid.setGridBeats (0.25);

    // Ohne Auswahl bleibt die Taste frei (sie dupliziert dann Clips im Arrangement).
    REQUIRE_FALSE (grid.keyPressed (duplicateKey));

    // C und E auswählen (Klick, Shift+Klick); zusammen reichen sie von 0 bis 0,75.
    auto notes = midiClips.getClip (clipId)->notes;
    uitest::click (grid, centreOf (grid, *findNote (notes, 60, 0.0)));
    uitest::click (
        grid, centreOf (grid, *findNote (notes, 64, 0.5)), uitest::leftButtonWith (juce::ModifierKeys::shiftModifier));
    REQUIRE (grid.getSelectedNotes().size() == 2);

    REQUIRE (grid.keyPressed (duplicateKey));
    TestEnvironment::pumpMessages (50);

    notes = midiClips.getClip (clipId)->notes;
    REQUIRE (notes.size() == 5);
    const auto* copyC = findNote (notes, 60, 0.75);
    const auto* copyE = findNote (notes, 64, 1.25);
    REQUIRE (copyC != nullptr);
    REQUIRE (copyE != nullptr);
    REQUIRE (copyC->lengthBeats == Catch::Approx (0.5));
    REQUIRE (copyC->velocity == 100);
    REQUIRE (copyE->velocity == 80);
    REQUIRE (env.projectService.getUndoHistory().done.back() == "Duplicate notes");

    // Die Kopien sind ausgewählt: Der Button dupliziert weiter, lückenlos dahinter.
    REQUIRE (grid.getSelectedNotes() == std::vector<int> { copyC->index, copyE->index });
    auto* button =
        dynamic_cast<juce::Button*> (uitest::findByTooltipStart (editor, "Duplicate: copy the selected notes"));
    REQUIRE (button != nullptr);
    button->onClick();
    TestEnvironment::pumpMessages (50);

    notes = midiClips.getClip (clipId)->notes;
    REQUIRE (notes.size() == 7);
    REQUIRE (findNote (notes, 60, 1.5) != nullptr);
    REQUIRE (findNote (notes, 64, 2.0) != nullptr);

    // Zwei Undo-Schritte zurück, einer wieder vor.
    env.projectService.undo();
    env.projectService.undo();
    TestEnvironment::pumpMessages (50);
    REQUIRE (midiClips.getClip (clipId)->notes.size() == 3);
    env.projectService.redo();
    TestEnvironment::pumpMessages (50);
    REQUIRE (midiClips.getClip (clipId)->notes.size() == 5);
}

TEST_CASE ("Key Editor: Duplikat beginnt am nächsten Rasterschritt und behält die Spielweise", "[ui][keyeditor]")
{
    TestEnvironment env;
    env.engineContext.registerInternalPlugins();
    fk::services::PluginService plugins { env.engineContext, env.projectService };
    fk::services::MidiClipService midiClips { env.projectService };
    REQUIRE (env.projectService.createProject (env.tempFolder, "Raster").has_value());

    auto* track = *env.trackService.createInstrumentTrack ("Synth", TestEnvironment::synthId (plugins));
    const auto clipId = *midiClips.createEmptyClip (*track, 0.0, 8.0);
    REQUIRE (midiClips.addNote (clipId, 67, 1.0, 0.4, 90).has_value());
    REQUIRE (midiClips.setArticulation (clipId, { 0 }, "stacc").has_value());

    fk::ui::NoteEditing editing { midiClips };
    editing.setClip (*midiClips.getClip (clipId));
    editing.selectAll();

    // 0,4 Schläge lang, Raster 0,25: Die Kopie beginnt nicht bei 1,4, sondern am Rasterschritt 1,5.
    editing.duplicateSelection (0.25);
    auto notes = midiClips.getClip (clipId)->notes;
    REQUIRE (notes.size() == 2);
    const auto* copy = findNote (notes, 67, 1.5);
    REQUIRE (copy != nullptr);
    REQUIRE (copy->articulation == "stacc");

    // Nach dem Neuladen ist die Kopie ausgewählt, nicht die Vorlage.
    editing.setClip (*midiClips.getClip (clipId));
    REQUIRE (editing.getSelection() == std::set<int> { copy->index });

    // Ohne Raster (0) schließt die Kopie genau am Ende an.
    editing.duplicateSelection (0.0);
    REQUIRE (findNote (midiClips.getClip (clipId)->notes, 67, 1.9) != nullptr);
}

TEST_CASE ("Key Editor: Alt+Ziehen legt eine Kopie ab, die Vorlage bleibt", "[ui][keyeditor]")
{
    TestEnvironment env;
    env.engineContext.registerInternalPlugins();
    fk::services::PluginService plugins { env.engineContext, env.projectService };
    fk::services::MidiClipService midiClips { env.projectService };
    REQUIRE (env.projectService.createProject (env.tempFolder, "AltZiehen").has_value());

    auto* track = *env.trackService.createInstrumentTrack ("Synth", TestEnvironment::synthId (plugins));
    const auto clipId = *midiClips.createEmptyClip (*track, 0.0, 8.0);
    REQUIRE (midiClips.addNote (clipId, 60, 1.0, 1.0, 100).has_value());

    fk::ui::NoteGrid grid { midiClips, env.timelineService };
    grid.setTool (fk::ui::Tool::select);
    grid.setGridBeats (0.25);
    grid.setClip (*midiClips.getClip (clipId));
    grid.addToDesktop (0); // der Klick holt den Tastaturfokus, das braucht ein Fenster

    // Zwei Schläge nach rechts und zwei Zeilen nach oben, mit Alt.
    const auto from = centreOf (grid, midiClips.getClip (clipId)->notes.front());
    const auto to =
        from + juce::Point<int> (static_cast<int> (2.0 * grid.getPixelsPerBeat()), -2 * fk::ui::NoteGrid::rowHeight);
    uitest::drag (grid, from, to, uitest::leftButtonWith (juce::ModifierKeys::altModifier));

    const auto notes = midiClips.getClip (clipId)->notes;
    REQUIRE (notes.size() == 2);
    REQUIRE (findNote (notes, 60, 1.0) != nullptr);
    REQUIRE (findNote (notes, 62, 3.0) != nullptr);
    REQUIRE (env.projectService.getUndoHistory().done.back() == "Copy notes");
}
