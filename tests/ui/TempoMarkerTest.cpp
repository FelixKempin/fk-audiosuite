#include "fk/services/SignatureService.h"
#include "fk/ui/SignatureTrack.h"
#include "fk/ui/Theme.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../services/TestEnvironment.h"
#include "UiTestSupport.h"

using fk::services::SignatureService;
using fk::tests::TestEnvironment;
namespace uitest = fk::tests::ui;

namespace
{
constexpr double pixelsPerSecond = 40.0;

/// Stelle eines Tempopunkts in der Tempolage (oberste Lage, 18 px hoch; Skala 40 bis 200 BPM mit 4 px Rand).
juce::Point<int> pointAt (double seconds, double bpm)
{
    const double y = 14.0 - (bpm - 40.0) / 160.0 * 10.0;
    return { fk::ui::theme::trackHeaderWidth + static_cast<int> (seconds * pixelsPerSecond), juce::roundToInt (y) };
}

/// Signaturspur ohne Einrasten, 40 Pixel je Sekunde.
struct Fixture
{
    TestEnvironment env;
    SignatureService signature { env.projectService };

    void configure (fk::ui::SignatureTrack& track)
    {
        fk::ui::LaneSettings settings;
        settings.mapping = { pixelsPerSecond, 0.0 };
        settings.snapEnabled = false;
        track.setSize (1200, fk::ui::SignatureTrack::totalHeight);
        track.setSettings (settings);
    }
};
} // namespace

TEST_CASE ("Signaturspur: Tempopunkt per Klick auswählen und mit Entf entfernen, der erste bleibt",
           "[ui][signature][tempo]")
{
    Fixture f;
    REQUIRE (f.env.projectService.createProject (f.env.tempFolder, "TempoWahl").has_value());
    REQUIRE (f.signature.insertTempoPoint (4.0, 90.0, false).has_value());

    fk::ui::SignatureTrack track { f.signature, f.env.timelineService };
    f.configure (track);
    juce::String error;
    track.onError = [&error] (const juce::String& message) { error = message; };
    REQUIRE (track.getSelectedTempoPoint() == -1);

    // Ohne Auswahl bleiben die Tasten frei (Entf löscht dann Clips im Arrangement).
    REQUIRE_FALSE (track.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));

    // Klick auf den zweiten Punkt wählt ihn aus, ohne ihn zu ändern.
    uitest::click (track, pointAt (4.0, 90.0));
    REQUIRE (track.getSelectedTempoPoint() == 1);
    REQUIRE (f.signature.getTempoPoints().size() == 2);
    REQUIRE (f.signature.getTempoPoints()[1].bpm == Catch::Approx (90.0));

    // Entf entfernt ihn; Undo bringt ihn zurück.
    REQUIRE (track.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
    REQUIRE (f.signature.getTempoPoints().size() == 1);
    REQUIRE (track.getSelectedTempoPoint() == -1);
    REQUIRE (f.env.projectService.getUndoHistory().done.back() == "Remove tempo point");
    f.env.projectService.undo();
    TestEnvironment::pumpMessages (50);
    REQUIRE (f.signature.getTempoPoints().size() == 2);

    // Der erste Punkt (Tempo am Projektanfang) lässt sich auswählen, aber nicht entfernen.
    uitest::click (track, pointAt (0.0, 120.0));
    REQUIRE (track.getSelectedTempoPoint() == 0);
    REQUIRE (track.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
    REQUIRE (f.signature.getTempoPoints().size() == 2);
    REQUIRE (error.isNotEmpty());
    REQUIRE (track.getSelectedTempoPoint() == 0);

    // Esc hebt die Auswahl auf.
    REQUIRE (track.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    REQUIRE (track.getSelectedTempoPoint() == -1);
}

TEST_CASE ("Signaturspur: Tempo des ausgewählten Punkts mit Wert und Pfeiltasten ändern, mit Undo",
           "[ui][signature][tempo]")
{
    Fixture f;
    REQUIRE (f.env.projectService.createProject (f.env.tempFolder, "TempoWert").has_value());
    REQUIRE (f.signature.insertTempoPoint (4.0, 90.0, true).has_value());

    fk::ui::SignatureTrack track { f.signature, f.env.timelineService };
    f.configure (track);
    uitest::click (track, pointAt (4.0, 90.0));
    REQUIRE (track.getSelectedTempoPoint() == 1);

    // Zahlenfeld: neuer Wert, die Rampe bleibt.
    track.setSelectedTempo (132.5);
    REQUIRE (f.signature.getTempoPoints()[1].bpm == Catch::Approx (132.5));
    REQUIRE (f.signature.getTempoPoints()[1].ramp);
    REQUIRE (f.env.projectService.getUndoHistory().done.back() == "Change tempo");

    // Pfeil hoch: +1 BPM, Shift+Pfeil runter: -0,1 BPM.
    REQUIRE (track.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    REQUIRE (f.signature.getTempoPoints()[1].bpm == Catch::Approx (133.5));
    REQUIRE (track.keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::shiftModifier, 0)));
    REQUIRE (f.signature.getTempoPoints()[1].bpm == Catch::Approx (133.4));

    // Drei Schritte zurück: wieder 90.
    f.env.projectService.undo();
    f.env.projectService.undo();
    f.env.projectService.undo();
    TestEnvironment::pumpMessages (50);
    REQUIRE (f.signature.getTempoPoints()[1].bpm == Catch::Approx (90.0));

    // Werte außerhalb der Grenzen des Service werden begrenzt, nicht abgelehnt.
    track.setSelectedTempo (5000.0);
    REQUIRE (f.signature.getTempoPoints()[1].bpm <= 400.0);
}

TEST_CASE ("Signaturspur: Rechtsklick wählt aus statt zu löschen, Ziehen und neuer Punkt behalten die Auswahl",
           "[ui][signature][tempo]")
{
    Fixture f;
    REQUIRE (f.env.projectService.createProject (f.env.tempFolder, "TempoMaus").has_value());
    REQUIRE (f.signature.insertTempoPoint (4.0, 90.0, false).has_value());

    fk::ui::SignatureTrack track { f.signature, f.env.timelineService };
    f.configure (track);

    // Rechtsklick: Punkt ist ausgewählt und noch da (das Menü bietet Entfernen an).
    uitest::click (track, pointAt (4.0, 90.0), uitest::rightButton());
    juce::PopupMenu::dismissAllActiveMenus();
    REQUIRE (track.getSelectedTempoPoint() == 1);
    REQUIRE (f.signature.getTempoPoints().size() == 2);

    // Klick ins Leere der Tempolage setzt einen Punkt, der sofort ausgewählt ist.
    uitest::click (track, pointAt (10.0, 120.0));
    REQUIRE (f.signature.getTempoPoints().size() == 3);
    REQUIRE (track.getSelectedTempoPoint() == 2);

    // Den mittleren Punkt nach rechts ziehen: Er bleibt ausgewählt und liegt später.
    const auto before = f.signature.getTempoPoints()[1].seconds;
    uitest::drag (track, pointAt (4.0, 90.0), pointAt (6.0, 90.0));
    REQUIRE (track.getSelectedTempoPoint() == 1);
    REQUIRE (f.signature.getTempoPoints()[1].seconds > before + 1.0);

    // Klick in eine andere Lage (Tonart) hebt die Auswahl des Tempopunkts auf.
    uitest::click (track, { fk::ui::theme::trackHeaderWidth + 700, 2 * fk::ui::SignatureTrack::laneHeight + 9 });
    REQUIRE (track.getSelectedTempoPoint() == -1);
}
