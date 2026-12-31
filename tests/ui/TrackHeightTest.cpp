#include "fk/services/AutomationService.h"
#include "fk/services/MarkerService.h"
#include "fk/services/MidiClipService.h"
#include "fk/services/MixerService.h"
#include "fk/services/SignatureService.h"
#include "fk/services/TransportService.h"
#include "fk/services/WaveformService.h"
#include "fk/ui/ArrangeView.h"
#include "fk/ui/Commands.h"

#include <catch2/catch_test_macros.hpp>

#include "../services/TestEnvironment.h"
#include "UiTestSupport.h"

using fk::tests::TestEnvironment;
using fk::ui::ArrangeView;
namespace uitest = fk::tests::ui;

namespace
{
/// Alles, was ein Arrangement braucht, in Aufbaureihenfolge.
struct ArrangeFixture
{
    TestEnvironment env;
    fk::services::TransportService transport { env.projectService };
    fk::services::WaveformService waveforms { env.projectService };
    fk::services::MixerService mixer { env.projectService };
    fk::services::MidiClipService midiClips { env.projectService };
    fk::services::AutomationService automation { env.projectService };
    fk::services::SignatureService signature { env.projectService };
    fk::services::MarkerService markers { env.projectService };

    [[nodiscard]] ArrangeView::Services services()
    {
        return { env.trackService, env.clipService, midiClips,  transport, env.timelineService,
                 waveforms,        mixer,           automation, signature, markers };
    }
};

juce::Component& require (juce::Component* component)
{
    REQUIRE (component != nullptr);
    return *component;
}

/// Zieht einen Griff um distanceY Pixel nach unten (negativ: nach oben).
void dragHandle (juce::Component& handle, int distanceY)
{
    const juce::Point<int> from (20, 3);
    uitest::drag (handle, from, from + juce::Point<int> (0, distanceY));
}

void doubleClick (juce::Component& handle)
{
    const juce::Point<int> at (20, 3);
    handle.mouseDoubleClick (uitest::mouseEventIn (handle, at, at, uitest::leftButtonWith (0), 2));
}
} // namespace

TEST_CASE ("ArrangeView: Unterkante des Spurkopfs ziehen ändert die Höhe dieser Spur", "[ui][height]")
{
    ArrangeFixture f;
    REQUIRE (f.env.projectService.createProject (f.env.tempFolder, "SpurZiehen").has_value());
    auto* first = *f.env.trackService.createAudioTrack ("Eins", 1);
    auto* second = *f.env.trackService.createAudioTrack ("Zwei", 1);

    ArrangeView view (f.services());
    view.setSize (900, 500);
    TestEnvironment::pumpMessages (50);

    auto& lane0 = require (uitest::findById (view, "lane0"));
    auto& lane1 = require (uitest::findById (view, "lane1"));
    auto& handle0 = require (uitest::findById (view, "heightHandle0"));
    const int normal = fk::services::TrackService::defaultTrackHeight;
    REQUIRE (lane0.getHeight() == normal);
    REQUIRE (lane1.getY() == normal);

    // Der Griff liegt an der Unterkante des ersten Spurkopfs, nicht über der Zeitachse.
    REQUIRE (handle0.getBottom() == lane0.getBottom());
    REQUIRE (handle0.getRight() <= lane0.getX());

    // 40 Pixel nach unten: nur diese Spur wird höher, die zweite rückt nach.
    dragHandle (handle0, 40);
    REQUIRE (lane0.getHeight() == normal + 40);
    REQUIRE (lane1.getY() == normal + 40);
    REQUIRE (lane1.getHeight() == normal);
    REQUIRE (f.env.trackService.getTrackHeight (*first) == normal + 40);
    REQUIRE (f.env.trackService.getTrackHeight (*second) == 0);
    REQUIRE (view.getRowHeight (*first) == normal + 40);

    // Weit nach oben: nie kleiner als die Mindesthöhe; weit nach unten: nie höher als die Höchsthöhe.
    dragHandle (handle0, -500);
    REQUIRE (lane0.getHeight() == fk::services::TrackService::minTrackHeight);
    dragHandle (handle0, 2000);
    REQUIRE (lane0.getHeight() == fk::services::TrackService::maxTrackHeight);

    // Doppelklick: zurück zur Höhe aller Spuren.
    doubleClick (handle0);
    REQUIRE (lane0.getHeight() == normal);
    REQUIRE (f.env.trackService.getTrackHeight (*first) == 0);
}

TEST_CASE ("ArrangeView: Höhe aller Spuren (Stufen, Alt+Mausrad) setzt eigene Höhen zurück und liegt im Projekt",
           "[ui][height]")
{
    ArrangeFixture f;
    REQUIRE (f.env.projectService.createProject (f.env.tempFolder, "AlleSpuren").has_value());
    auto* first = *f.env.trackService.createAudioTrack ("Eins", 1);
    REQUIRE (f.env.trackService.createAudioTrack ("Zwei", 1).has_value());

    ArrangeView view (f.services());
    view.setSize (900, 500);
    TestEnvironment::pumpMessages (50);
    REQUIRE (view.getTrackHeight() == ArrangeView::mediumTrackHeight);

    view.setRowHeight (*first, 150);
    REQUIRE (require (uitest::findById (view, "lane0")).getHeight() == 150);

    // Groß für alle: beide Spuren 120, die eigene Höhe der ersten entfällt.
    view.setTrackHeight (ArrangeView::largeTrackHeight);
    REQUIRE (require (uitest::findById (view, "lane0")).getHeight() == 120);
    REQUIRE (require (uitest::findById (view, "lane1")).getHeight() == 120);
    REQUIRE (f.env.trackService.getTrackHeight (*first) == 0);

    // Grenzen der Höhe aller Spuren wie bisher: 56 bis 160.
    view.setTrackHeight (10);
    REQUIRE (view.getTrackHeight() == ArrangeView::minTrackHeight);
    view.setTrackHeight (1000);
    REQUIRE (view.getTrackHeight() == ArrangeView::maxTrackHeight);

    // Alt+Mausrad: eine Stufe kleiner bzw. größer.
    view.setTrackHeight (ArrangeView::mediumTrackHeight);
    const juce::Point<int> at (400, 200);
    const auto wheelEvent = uitest::mouseEventIn (view, at, at, juce::ModifierKeys (juce::ModifierKeys::altModifier));
    view.mouseWheelMove (wheelEvent, { 0.0f, 1.0f, false, false, false });
    REQUIRE (view.getTrackHeight() == ArrangeView::mediumTrackHeight + ArrangeView::trackHeightStep);
    view.mouseWheelMove (wheelEvent, { 0.0f, -1.0f, false, false, false });
    view.mouseWheelMove (wheelEvent, { 0.0f, -1.0f, false, false, false });
    REQUIRE (view.getTrackHeight() == ArrangeView::minTrackHeight);

    // Speichern und Öffnen: Höhe aller Spuren und die eigene Höhe einer Spur sind wieder da.
    view.setTrackHeight (88);
    view.setRowHeight (*first, 140);
    REQUIRE (f.env.projectService.saveProject().has_value());
    const auto editFile = f.env.projectService.getEditFile();
    f.env.projectService.closeProject();
    REQUIRE (f.env.projectService.openProject (editFile).has_value());
    TestEnvironment::pumpMessages (50);
    REQUIRE (view.getTrackHeight() == 88);
    REQUIRE (require (uitest::findById (view, "lane0")).getHeight() == 140);
    REQUIRE (require (uitest::findById (view, "lane1")).getHeight() == 88);

    // Die Befehle dazu stehen in der Befehlstabelle: Shift+H größer, Shift+G kleiner (senkrechter Zoom wie in Cubase).
    REQUIRE (juce::String (fk::ui::infoFor (fk::ui::Command::tracksLarger).defaultKeys.front()) == "shift + H");
    REQUIRE (juce::String (fk::ui::infoFor (fk::ui::Command::tracksSmaller).defaultKeys.front()) == "shift + G");
}

TEST_CASE ("ArrangeView: Tempolage der Signaturspur an der Unterkante höher ziehen, im Projekt gespeichert",
           "[ui][height][signature]")
{
    ArrangeFixture f;
    REQUIRE (f.env.projectService.createProject (f.env.tempFolder, "TempoHoehe").has_value());
    REQUIRE (f.env.trackService.createAudioTrack ("Eins", 1).has_value());

    ArrangeView view (f.services());
    view.setSize (900, 500);
    TestEnvironment::pumpMessages (50);

    auto& handle = require (uitest::findById (view, "signatureHeightHandle"));
    auto* signatureTrack = dynamic_cast<fk::ui::SignatureTrack*> (handle.getParentComponent());
    REQUIRE (signatureTrack != nullptr);
    auto& lane0 = require (uitest::findById (view, "lane0"));
    const int laneScreenY = lane0.getScreenY();
    REQUIRE (signatureTrack->getHeight() == fk::ui::SignatureTrack::totalHeight);

    // 60 Pixel nach unten: Die Signaturspur wächst um die Tempolage, die Spuren rücken nach unten.
    dragHandle (handle, 60);
    REQUIRE (f.signature.getTempoLaneHeight() == fk::ui::SignatureTrack::laneHeight + 60);
    REQUIRE (signatureTrack->getHeight() == fk::ui::SignatureTrack::totalHeight + 60);
    REQUIRE (lane0.getScreenY() == laneScreenY + 60);
    REQUIRE (handle.getBottom() == f.signature.getTempoLaneHeight()); // Griff wandert mit der Tempolage

    // Grenzen: nie niedriger als eine Lage, nie höher als das Maximum.
    dragHandle (handle, -1000);
    REQUIRE (f.signature.getTempoLaneHeight() == fk::services::SignatureService::minTempoLaneHeight);
    dragHandle (handle, 5000);
    REQUIRE (f.signature.getTempoLaneHeight() == fk::services::SignatureService::maxTempoLaneHeight);

    // Doppelklick: Standardhöhe.
    doubleClick (handle);
    REQUIRE (signatureTrack->getHeight() == fk::ui::SignatureTrack::totalHeight);

    // Im Projekt gespeichert; ein neues Projekt beginnt wieder mit der Standardhöhe.
    dragHandle (handle, 42);
    REQUIRE (f.env.projectService.saveProject().has_value());
    const auto editFile = f.env.projectService.getEditFile();
    f.env.projectService.closeProject();
    REQUIRE (f.env.projectService.createProject (f.env.tempFolder.getChildFile ("zwei"), "Neu").has_value());
    TestEnvironment::pumpMessages (50);
    REQUIRE (signatureTrack->getHeight() == fk::ui::SignatureTrack::totalHeight);
    f.env.projectService.closeProject();
    REQUIRE (f.env.projectService.openProject (editFile).has_value());
    TestEnvironment::pumpMessages (50);
    REQUIRE (signatureTrack->getHeight() == fk::ui::SignatureTrack::totalHeight + 42);
}
