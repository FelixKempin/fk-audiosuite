#include "fk/services/FactoryTemplates.h"

#include <catch2/catch_test_macros.hpp>

#include "TestEnvironment.h"

using fk::tests::TestEnvironment;

namespace
{

/// Die Services, die der Aufbau der Startpunkte braucht. Im Test gibt es nur die eingebauten Plugins:
/// FK Orchestra, FK Drums, FK Rig und FK Grand fehlen und müssen als fehlend gemeldet werden.
struct TemplateEnvironment
{
    explicit TemplateEnvironment (TestEnvironment& environment)
        : env (environment)
    {
        env.engineContext.registerInternalPlugins();
        REQUIRE (env.projectService.createProject (env.tempFolder, "Startpunkt").has_value());
    }

    [[nodiscard]] fk::services::FactoryTemplates factory()
    {
        return fk::services::FactoryTemplates (
            { env.projectService, env.trackService, mixer, plugins, sends, expressionMaps });
    }

    [[nodiscard]] fk::services::TrackHandle* trackNamed (const juce::String& name) const
    {
        for (auto* track : env.trackService.getAudioTracks())
            if (env.trackService.getTrackInfo (*track).name == name)
                return track;

        return nullptr;
    }

    TestEnvironment& env;
    fk::services::MixerService mixer { env.projectService };
    fk::services::PluginService plugins { env.engineContext, env.projectService };
    fk::services::SendService sends { env.projectService, env.trackService };
    fk::services::ExpressionMapService expressionMaps { env.projectService,
                                                        env.trackService,
                                                        env.tempFolder.getChildFile ("Maps") };
};

} // namespace

TEST_CASE ("FactoryTemplates: Orchester (Tutti) hat Sektionen in Ordnern, Busse und Expression Maps",
           "[services][templates]")
{
    TestEnvironment env;
    TemplateEnvironment t (env);

    const auto missing = t.factory().build ("orchestra-tutti");

    REQUIRE (missing.has_value());
    REQUIRE (missing->contains ("FK Orchestra")); // im Test nicht installiert
    REQUIRE (env.trackService.getFolders().size() == 5);

    auto* violins = t.trackNamed ("Violins I");
    auto* stringsBus = t.trackNamed ("Strings Bus");
    auto* orchestraBus = t.trackNamed ("Orchestra Bus");
    REQUIRE (violins != nullptr);
    REQUIRE (stringsBus != nullptr);
    REQUIRE (orchestraBus != nullptr);

    // Routing: Spur in den Sektionsbus, der in den Orchesterbus, der in den Master.
    REQUIRE (env.trackService.getOutputId (*violins) == env.trackService.getTrackId (*stringsBus));
    REQUIRE (env.trackService.getOutputId (*stringsBus) == env.trackService.getTrackId (*orchestraBus));
    REQUIRE (env.trackService.getTrackInfo (*violins).kind == fk::services::TrackKind::instrument);
    REQUIRE (env.trackService.getParentFolder (*violins) != nullptr);
    REQUIRE (env.trackService.getParentFolder (*violins) == env.trackService.getParentFolder (*stringsBus));

    const auto map = t.expressionMaps.getMapForTrack (*violins);
    REQUIRE (map.has_value());
    REQUIRE (map->id == fk::services::ExpressionMapService::orchestraStringsId);
    REQUIRE (t.expressionMaps.getMapForTrack (*t.trackNamed ("Horns"))->id ==
             fk::services::ExpressionMapService::orchestraBrassId);
    REQUIRE (t.expressionMaps.getMapForTrack (*t.trackNamed ("Timpani"))->id ==
             fk::services::ExpressionMapService::orchestraTimpaniId);
    REQUIRE_FALSE (env.projectService.canUndo()); // der Aufbau ist kein Arbeitsschritt
}

TEST_CASE ("FactoryTemplates: Band hat Dopplungen, Busse und Sends auf Hall und Delay", "[services][templates]")
{
    TestEnvironment env;
    TemplateEnvironment t (env);

    const auto missing = t.factory().build ("band");

    REQUIRE (missing.has_value());
    REQUIRE (t.sends.getFxTracks().size() == 2);

    for (const auto* name : { "Drums",
                              "Bass",
                              "Guitar 1 L",
                              "Guitar 1 R (Double)",
                              "Guitar 2 L",
                              "Guitar 2 R (Double)",
                              "Lead Vocal",
                              "Lead Vocal Double L",
                              "Lead Vocal Double R",
                              "Backing Vocal 1",
                              "Backing Vocal 1 Double",
                              "Backing Vocal 2",
                              "Backing Vocal 2 Double" })
    {
        INFO (name);
        REQUIRE (t.trackNamed (name) != nullptr);
    }

    // Dopplungen stehen sich im Panorama gegenüber.
    REQUIRE (t.mixer.getPan (*t.trackNamed ("Guitar 1 L")) < -0.5f);
    REQUIRE (t.mixer.getPan (*t.trackNamed ("Guitar 1 R (Double)")) > 0.5f);

    auto* lead = t.trackNamed ("Lead Vocal");
    REQUIRE (env.trackService.getOutputId (*lead) == env.trackService.getTrackId (*t.trackNamed ("Vocals Bus")));
    REQUIRE (env.trackService.getOutputId (*t.trackNamed ("Backing Vocal 1")) ==
             env.trackService.getTrackId (*t.trackNamed ("Backing Vocals Bus")));
    REQUIRE (t.plugins.getInserts (*lead).size() == 2); // FK EQ und FK Compressor sind eingebaut

    int numSends = 0;

    for (const auto& send : t.sends.getSends (*lead))
        numSends += send.exists ? 1 : 0;

    REQUIRE (numSends == 2);
}

TEST_CASE ("FactoryTemplates: jede Vorlage lässt sich bauen, unbekannte Kennung ist ein Fehler",
           "[services][templates]")
{
    for (const auto& info : fk::services::FactoryTemplates::getTemplates())
    {
        TestEnvironment env;
        TemplateEnvironment t (env);
        INFO (info.id);

        REQUIRE (t.factory().build (info.id).has_value());
        REQUIRE_FALSE (env.trackService.getAudioTracks().empty());
    }

    TestEnvironment env;
    TemplateEnvironment t (env);
    REQUIRE_FALSE (t.factory().build ("gibt-es-nicht").has_value());
}
