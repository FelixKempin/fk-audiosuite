#include "fk/services/AutomationService.h"
#include "fk/services/MarkerService.h"
#include "fk/services/ProjectSettingsService.h"
#include "fk/services/TransportService.h"
#include "fk/ui/TimeRuler.h"
#include "fk/ui/TransportBar.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../services/TestEnvironment.h"
#include "UiTestSupport.h"

using fk::tests::TestEnvironment;
namespace uitest = fk::tests::ui;

TEST_CASE ("TimelineService: kein Loop-Bereich heißt Locatoren beisammen und Loop aus", "[services][timeline][loop]")
{
    TestEnvironment env;
    fk::services::TransportService transport { env.projectService };
    REQUIRE (env.projectService.createProject (env.tempFolder, "KeinLoop").has_value());

    // Neues Projekt: kein Bereich, und Loop lässt sich ohne Bereich nicht einschalten.
    REQUIRE_FALSE (env.timelineService.hasLoopRange());
    env.timelineService.setLooping (true);
    REQUIRE_FALSE (env.timelineService.isLooping());

    env.timelineService.setLoopRange ({ 2.0, 6.0 });
    env.timelineService.setLooping (true);
    REQUIRE (env.timelineService.hasLoopRange());
    REQUIRE (env.timelineService.isLooping());

    // Entfernen: Bereich weg, Loop aus, Punch aus (beide brauchen den Bereich).
    env.timelineService.setLooping (false);
    transport.setPunchEnabled (true);
    env.timelineService.clearLoopRange();
    REQUIRE_FALSE (env.timelineService.hasLoopRange());
    REQUIRE_FALSE (env.timelineService.isLooping());
    REQUIRE_FALSE (transport.isPunchEnabled());
    REQUIRE (env.timelineService.getLoopRange().startSeconds == Catch::Approx (0.0));
    REQUIRE (env.timelineService.getLoopRange().endSeconds == Catch::Approx (0.0));

    // Ein leer gesetzter Bereich (beide Locatoren an einer Stelle) schaltet Loop ebenfalls ab.
    env.timelineService.setLoopRange ({ 2.0, 6.0 });
    env.timelineService.setLooping (true);
    env.timelineService.setLoopRange ({ 3.0, 3.0 });
    REQUIRE_FALSE (env.timelineService.hasLoopRange());
    REQUIRE_FALSE (env.timelineService.isLooping());
}

TEST_CASE ("TimelineService: Loop-Bereich und sein Fehlen überleben Speichern und Öffnen", "[services][timeline][loop]")
{
    TestEnvironment env;
    REQUIRE (env.projectService.createProject (env.tempFolder, "LoopSpeichern").has_value());
    (void) *env.trackService.createAudioTrack ("Spur", 1); // etwas zum Speichern

    env.timelineService.setLoopRange ({ 2.0, 6.0 });
    env.timelineService.setLooping (true);
    REQUIRE (env.projectService.saveProject().has_value());
    const auto editFile = env.projectService.getEditFile();
    env.projectService.closeProject();
    REQUIRE (env.projectService.openProject (editFile).has_value());
    REQUIRE (env.timelineService.isLooping());
    REQUIRE (env.timelineService.getLoopRange().startSeconds == Catch::Approx (2.0));
    REQUIRE (env.timelineService.getLoopRange().endSeconds == Catch::Approx (6.0));

    env.timelineService.clearLoopRange();
    REQUIRE (env.projectService.saveProject().has_value());
    env.projectService.closeProject();
    REQUIRE (env.projectService.openProject (editFile).has_value());
    REQUIRE_FALSE (env.timelineService.hasLoopRange());
    REQUIRE_FALSE (env.timelineService.isLooping());

    // Älterer Stand: "Loop an" ohne Bereich gespeichert. Nach dem Öffnen ist Loop aus, und das
    // Projekt gilt dadurch nicht als geändert.
    env.projectService.getEdit()->getTransport().looping = true;
    REQUIRE (env.projectService.saveProject().has_value());
    env.projectService.closeProject();
    REQUIRE (env.projectService.openProject (editFile).has_value());
    REQUIRE_FALSE (env.timelineService.isLooping());
    REQUIRE_FALSE (env.projectService.isModified());
}

TEST_CASE ("Lineal: Rechtsklick auf den Loop-Bereich entfernt ihn, daneben nicht", "[ui][loop]")
{
    TestEnvironment env;
    fk::services::TransportService transport { env.projectService };
    REQUIRE (env.projectService.createProject (env.tempFolder, "Lineal").has_value());

    fk::ui::TimeRuler ruler { transport, env.timelineService };
    ruler.setSize (800, 24);
    ruler.setTimeMapping ({ 40.0, 0.0 }); // 40 Pixel je Sekunde
    ruler.setSnapEnabled (false);

    // Ziehen von 2 s bis 6 s setzt den Bereich und schaltet Loop ein.
    uitest::drag (ruler, { 80, 5 }, { 240, 5 });
    REQUIRE (env.timelineService.isLooping());
    REQUIRE (env.timelineService.getLoopRange().startSeconds == Catch::Approx (2.0));
    REQUIRE (env.timelineService.getLoopRange().endSeconds == Catch::Approx (6.0));

    // Rechtsklick neben dem Bereich (bei 10 s) lässt ihn stehen.
    uitest::click (ruler, { 400, 5 }, uitest::rightButton());
    REQUIRE (env.timelineService.hasLoopRange());
    REQUIRE (env.timelineService.isLooping());

    // Rechtsklick auf den Bereich (bei 4 s) entfernt ihn; der Positionszeiger bleibt, wo er war.
    transport.setPositionSeconds (1.0);
    uitest::click (ruler, { 160, 5 }, uitest::rightButton());
    REQUIRE_FALSE (env.timelineService.hasLoopRange());
    REQUIRE_FALSE (env.timelineService.isLooping());
    REQUIRE (transport.getPositionSeconds() == Catch::Approx (1.0));

    // Linksklick setzt weiter den Positionszeiger.
    uitest::click (ruler, { 200, 5 });
    REQUIRE (transport.getPositionSeconds() == Catch::Approx (5.0));
}

TEST_CASE ("Transportleiste: Loop-Button bleibt ohne Loop-Bereich aus und sagt warum", "[ui][loop]")
{
    TestEnvironment env;
    fk::services::TransportService transport { env.projectService };
    fk::services::AutomationService automation { env.projectService };
    fk::services::MarkerService markers { env.projectService };
    fk::services::ProjectSettingsService projectSettings { env.engineContext, env.projectService };
    REQUIRE (env.projectService.createProject (env.tempFolder, "LoopButton").has_value());

    fk::ui::TransportBar bar ({ transport, env.timelineService, automation, markers, projectSettings });
    bar.setSize (1600, 40);
    juce::String message;
    bar.onMessage = [&message] (const juce::String& text) { message = text; };
    auto* loopButton = dynamic_cast<juce::Button*> (uitest::findByTooltipStart (bar, "Loop on/off"));
    REQUIRE (loopButton != nullptr);

    bar.toggleLoop();
    REQUIRE_FALSE (env.timelineService.isLooping());
    REQUIRE_FALSE (loopButton->getToggleState());
    REQUIRE (message.startsWith ("No loop range"));

    // Mit Bereich schaltet derselbe Weg ein und Punch aus; Entfernen schaltet den Button wieder ab.
    env.timelineService.setLoopRange ({ 1.0, 5.0 });
    transport.setPunchEnabled (true);
    bar.toggleLoop();
    REQUIRE (env.timelineService.isLooping());
    REQUIRE_FALSE (transport.isPunchEnabled());
    REQUIRE (loopButton->getToggleState());

    bar.clearLoopRange();
    TestEnvironment::pumpMessages (50);
    REQUIRE_FALSE (env.timelineService.hasLoopRange());
    REQUIRE_FALSE (loopButton->getToggleState());
}
