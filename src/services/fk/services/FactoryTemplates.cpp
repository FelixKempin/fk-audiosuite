#include "fk/services/FactoryTemplates.h"

#include "fk/plugins/i18n/Text.h"

namespace fk::services
{

namespace
{
constexpr auto orchestraTuttiId = "orchestra-tutti";
constexpr auto stringOrchestraId = "string-orchestra";
constexpr auto bandId = "band";
constexpr auto songwriterId = "singer-songwriter";

constexpr auto orchestraPlugin = "FK Orchestra";
constexpr auto drumsPlugin = "FK Drums";
constexpr auto grandPlugin = "FK Grand";
constexpr auto rigPlugin = "FK Rig";

const juce::Colour woodwindColour (0xff5fbf6a);
const juce::Colour brassColour (0xffe0a030);
const juce::Colour percussionColour (0xffb06ad8);
const juce::Colour keysColour (0xff4fc4c4);
const juce::Colour stringColour (0xff4f8cff);
const juce::Colour drumColour (0xffd05a5a);
const juce::Colour guitarColour (0xffe0a030);
const juce::Colour vocalColour (0xff5fbf6a);
const juce::Colour busColour (0xff8a93a6);
const juce::Colour fxColour (0xffe994d0);

/// Wert eines Plugin-Parameters über seinen Anzeigetext setzen ("Violins I", "16"). Der Parameter wird am
/// Namen erkannt, weil ein VST3 dem Host statt der Kennung nur eine Nummer nennt. Gesucht wird die Stufe, deren
/// Text passt; so hängt die Vorlage nicht an der Reihenfolge im Katalog des Plugins.
bool setChoiceByText (juce::AudioPluginInstance& instance, const juce::String& parameterName, const juce::String& text)
{
    for (auto* parameter : instance.getParameters())
    {
        if (! parameter->getName (64).equalsIgnoreCase (parameterName))
            continue;

        const int numSteps = parameter->getNumSteps();

        if (numSteps < 2 || numSteps > 1024)
            return false;

        for (int step = 0; step < numSteps; ++step)
        {
            const float value = static_cast<float> (step) / static_cast<float> (numSteps - 1);

            if (parameter->getText (value, 64).trim().equalsIgnoreCase (text))
            {
                parameter->setValueNotifyingHost (value);
                return true;
            }
        }

        return false;
    }

    return false;
}

/// Legt Ordner, Gruppen, Spuren und Sends an und merkt sich, was fehlte. Lebt nur für einen Aufbau.
class Builder final
{
public:
    /// Eine Spur mit Mischpult-Stellung; pan −1..1, volumeDb am Spurregler.
    struct Mix
    {
        float pan = 0.0f;
        float volumeDb = 0.0f;
    };

    explicit Builder (const FactoryTemplates::Services& builderServices)
        : s (builderServices)
    {
        for (const auto& plugin : s.plugins.getAllPlugins())
            knownPlugins.push_back (plugin);
    }

    [[nodiscard]] FolderHandle* folder (const juce::String& name, juce::Colour colour)
    {
        const auto created = s.tracks.createFolderTrack (name);

        if (! created)
            return nullptr;

        s.tracks.setFolderColour (**created, colour);
        return *created;
    }

    /// Gruppenspur; into = Ordner, output = Zielgruppe (nullptr = Master).
    [[nodiscard]] TrackHandle*
    group (const juce::String& name, juce::Colour colour, FolderHandle* into, TrackHandle* output)
    {
        const auto created = s.tracks.createGroupTrack (name);
        return created ? place (*created, colour, into, output, {}) : nullptr;
    }

    /// Instrumentenspur mit dem Plugin; fehlt es, eine Spur mit dem eingebauten FK Synth, damit sie MIDI trägt.
    [[nodiscard]] TrackHandle*
    instrument (const juce::String& name, const juce::String& pluginName, juce::Colour colour, Mix mix)
    {
        auto pluginId = findPlugin (pluginName, true);

        if (pluginId.isEmpty())
        {
            missing.addIfNotAlreadyThere (pluginName);
            pluginId = findPlugin ("FK Synth", true);
        }

        const auto created = s.tracks.createInstrumentTrack (name, pluginId);
        return created ? place (*created, colour, currentFolder, currentOutput, mix) : nullptr;
    }

    /// FK-Orchestra-Spur: Instrument und Besetzung über die Anzeigetexte des Plugins, dazu die Expression Map.
    void orchestra (const juce::String& name,
                    const juce::String& instrumentText,
                    const juce::String& ensembleText,
                    const juce::String& mapId,
                    Mix mix)
    {
        auto* track = instrument (name, orchestraPlugin, currentColour, mix);

        if (track == nullptr)
            return;

        if (auto* instance = instrumentInstance (*track); instance != nullptr && instance->getName() == orchestraPlugin)
        {
            if (! setChoiceByText (*instance, "instrument", instrumentText))
                problems.add (name + ": instrument " + instrumentText);

            // Das Plugin nennt die Besetzungen "Solo", "2 players", "16 players".
            const auto ensembleChoice = ensembleText == "1" ? juce::String ("Solo") : ensembleText + " players";

            if (ensembleText.isNotEmpty() && ! setChoiceByText (*instance, "ensemble", ensembleChoice))
                problems.add (name + ": ensemble " + ensembleText);
        }

        if (mapId.isNotEmpty())
            if (const auto assigned = s.expressionMaps.setMapForTrack (*track, mapId); ! assigned)
                problems.add (name + ": " + juce::String (assigned.error().message));
    }

    [[nodiscard]] TrackHandle*
    audio (const juce::String& name, int numChannels, Mix mix, const juce::StringArray& inserts = {})
    {
        const auto created = s.tracks.createAudioTrack (name, numChannels);

        if (! created)
            return nullptr;

        for (const auto& insertName : inserts)
            insert (**created, insertName);

        return place (*created, currentColour, currentFolder, currentOutput, mix);
    }

    void insert (TrackHandle& track, const juce::String& pluginName)
    {
        const auto pluginId = findPlugin (pluginName, false);

        if (pluginId.isEmpty())
        {
            missing.addIfNotAlreadyThere (pluginName);
            return;
        }

        if (const auto inserted = s.plugins.insertPlugin (track, pluginId); ! inserted)
            problems.add (pluginName + ": " + juce::String (inserted.error().message));
    }

    [[nodiscard]] TrackHandle* fx (const juce::String& name, const juce::String& pluginName)
    {
        const auto created = s.sends.createFxTrack (name);

        if (! created)
            return nullptr;

        s.tracks.setTrackColour (**created, fxColour);
        insert (**created, pluginName);
        return *created;
    }

    void send (TrackHandle* track, TrackHandle* fxTrack, float gainDb)
    {
        if (track == nullptr || fxTrack == nullptr)
            return;

        if (const auto sent = s.sends.setSendLevel (*track, s.tracks.getTrackId (*fxTrack), gainDb); ! sent)
            problems.add (juce::String (sent.error().message));
    }

    /// Ab hier landen neue Spuren in diesem Ordner, gehen in diese Gruppe und tragen diese Farbe.
    void section (FolderHandle* newFolder, TrackHandle* newOutput, juce::Colour newColour)
    {
        currentFolder = newFolder;
        currentOutput = newOutput;
        currentColour = newColour;
    }

    /// Gruppe ans Ende ihres Ordners legen (nach den Spuren, die in sie münden).
    void moveIntoFolder (TrackHandle* track, FolderHandle* into)
    {
        if (track == nullptr || into == nullptr)
            return;

        if (const auto moved = s.tracks.moveIntoFolder (*track, into); ! moved)
            problems.add (juce::String (moved.error().message));
    }

    /// Das Routing erst am Ende setzen: Vorher verschieben sich Spuren noch in Ordner.
    void applyRouting()
    {
        for (const auto& [track, output] : routing)
            if (const auto routed = s.tracks.setOutput (*track, s.tracks.getTrackId (*output)); ! routed)
                problems.add (s.tracks.getTrackInfo (*track).name + ": " + juce::String (routed.error().message));
    }

    juce::StringArray missing;  ///< Namen fehlender Plugins
    juce::StringArray problems; ///< alles andere, das nicht gelang (für das Log)

private:
    [[nodiscard]] TrackHandle*
    place (TrackHandle* track, juce::Colour colour, FolderHandle* into, TrackHandle* output, Mix mix)
    {
        s.tracks.setTrackColour (*track, colour);
        s.mixer.setPan (*track, mix.pan);
        s.mixer.setVolumeDb (*track, mix.volumeDb);

        if (into != nullptr)
            if (const auto moved = s.tracks.moveIntoFolder (*track, into); ! moved)
                problems.add (juce::String (moved.error().message));

        if (output != nullptr)
            routing.emplace_back (track, output);

        return track;
    }

    [[nodiscard]] juce::String findPlugin (const juce::String& name, bool isInstrument) const
    {
        for (const auto& plugin : knownPlugins)
            if (plugin.name == name && plugin.isInstrument == isInstrument)
                return plugin.id;

        return {};
    }

    [[nodiscard]] static juce::AudioPluginInstance* instrumentInstance (TrackHandle& track)
    {
        for (auto plugin : track.pluginList.getPlugins())
            if (auto* external = dynamic_cast<te::ExternalPlugin*> (plugin); external != nullptr && external->isSynth())
                return external->getAudioPluginInstance();

        return nullptr;
    }

    const FactoryTemplates::Services& s;
    std::vector<PluginInfo> knownPlugins;
    std::vector<std::pair<TrackHandle*, TrackHandle*>> routing;
    FolderHandle* currentFolder = nullptr;
    TrackHandle* currentOutput = nullptr;
    juce::Colour currentColour = busColour;
};

constexpr auto woodwindsMap = ExpressionMapService::orchestraWoodwindsId;
constexpr auto brassMap = ExpressionMapService::orchestraBrassId;
constexpr auto timpaniMap = ExpressionMapService::orchestraTimpaniId;

/// Sitzordnung als Panorama: amerikanische Aufstellung vom Dirigenten aus (Violinen links, Bässe rechts).
void addStrings (Builder& b, TrackHandle* orchestraBus)
{
    auto* folder = b.folder ("Strings", stringColour);
    auto* bus = b.group ("Strings Bus", stringColour, nullptr, orchestraBus);
    b.section (folder, bus, stringColour);
    const auto map = ExpressionMapService::orchestraStringsId;
    b.orchestra ("Violins I", "Violins I", "16", map, { -0.34f, -3.0f });
    b.orchestra ("Violins II", "Violins II", "14", map, { -0.14f, -3.0f });
    b.orchestra ("Violas", "Violas", "12", map, { 0.10f, -3.0f });
    b.orchestra ("Cellos", "Cellos", "10", map, { 0.24f, -3.0f });
    b.orchestra ("Double Basses", "Double Basses", "8", map, { 0.36f, -3.0f });
    b.moveIntoFolder (bus, folder);
}

void addWoodwinds (Builder& b, TrackHandle* orchestraBus)
{
    auto* folder = b.folder ("Woodwinds", woodwindColour);
    auto* bus = b.group ("Woodwinds Bus", woodwindColour, nullptr, orchestraBus);
    b.section (folder, bus, woodwindColour);
    b.orchestra ("Piccolo", "Piccolo", "", woodwindsMap, { -0.16f, -8.0f });
    b.orchestra ("Flutes", "Flutes", "2", woodwindsMap, { -0.12f, -6.0f });
    b.orchestra ("Oboes", "Oboes", "2", woodwindsMap, { 0.08f, -6.0f });
    b.orchestra ("English Horn", "English Horn", "", woodwindsMap, { 0.14f, -6.0f });
    b.orchestra ("Clarinets", "Clarinets", "2", woodwindsMap, { -0.10f, -6.0f });
    b.orchestra ("Bass Clarinet", "Bass Clarinet", "", woodwindsMap, { -0.18f, -6.0f });
    b.orchestra ("Bassoons", "Bassoons", "2", woodwindsMap, { 0.10f, -6.0f });
    b.orchestra ("Contrabassoon", "Contrabassoon", "", woodwindsMap, { 0.18f, -6.0f });
    b.moveIntoFolder (bus, folder);
}

void addBrass (Builder& b, TrackHandle* orchestraBus)
{
    auto* folder = b.folder ("Brass", brassColour);
    auto* bus = b.group ("Brass Bus", brassColour, nullptr, orchestraBus);
    b.section (folder, bus, brassColour);
    b.orchestra ("Horns", "Horns", "4", brassMap, { -0.30f, -6.0f });
    b.orchestra ("Trumpets", "Trumpets", "3", brassMap, { 0.14f, -6.0f });
    b.orchestra ("Trombones", "Trombones", "2", brassMap, { 0.28f, -6.0f });
    b.orchestra ("Bass Trombone", "Bass Trombone", "", brassMap, { 0.34f, -6.0f });
    b.orchestra ("Tuba", "Tuba", "1", brassMap, { 0.40f, -6.0f });
    b.moveIntoFolder (bus, folder);
}

void addPercussion (Builder& b, TrackHandle* orchestraBus)
{
    auto* folder = b.folder ("Percussion", percussionColour);
    auto* bus = b.group ("Percussion Bus", percussionColour, nullptr, orchestraBus);
    b.section (folder, bus, percussionColour);
    b.orchestra ("Timpani", "Timpani", "", timpaniMap, { -0.10f, -6.0f });
    b.orchestra ("Snare Drum", "Snare Drum", "1", "", { 0.10f, -8.0f });
    b.orchestra ("Bass Drum", "Bass Drum", "1", "", { -0.20f, -8.0f });
    b.orchestra ("Cymbals", "Cymbals", "", "", { 0.20f, -8.0f });
    b.orchestra ("Tam-Tam", "Tam-Tam", "", "", { 0.30f, -8.0f });
    b.orchestra ("Glockenspiel", "Glockenspiel", "", "", { -0.30f, -8.0f });
    b.orchestra ("Xylophone", "Xylophone", "", "", { -0.36f, -8.0f });
    b.orchestra ("Tubular Bells", "Tubular Bells", "", "", { 0.36f, -8.0f });
    b.moveIntoFolder (bus, folder);
}

void addHarpAndKeys (Builder& b, TrackHandle* orchestraBus)
{
    auto* folder = b.folder ("Harp and Keys", keysColour);
    auto* bus = b.group ("Harp and Keys Bus", keysColour, nullptr, orchestraBus);
    b.section (folder, bus, keysColour);
    b.orchestra ("Harp", "Harp", "1", "", { -0.40f, -6.0f });
    b.orchestra ("Celesta", "Celesta", "", "", { -0.44f, -8.0f });
    b.moveIntoFolder (bus, folder);
}

void buildOrchestraTutti (Builder& b)
{
    // Partiturordnung von oben nach unten; alle Sektionen münden in einen Orchester-Bus für die Summe.
    auto* orchestraBus = b.group ("Orchestra Bus", busColour, nullptr, nullptr);
    addWoodwinds (b, orchestraBus);
    addBrass (b, orchestraBus);
    addPercussion (b, orchestraBus);
    addHarpAndKeys (b, orchestraBus);
    addStrings (b, orchestraBus);
}

void buildStringOrchestra (Builder& b)
{
    addStrings (b, nullptr);
}

void addVocals (Builder& b, TrackHandle* reverb, TrackHandle* delay, int numBackingVoices)
{
    auto* folder = b.folder ("Vocals", vocalColour);
    auto* bus = b.group ("Vocals Bus", vocalColour, nullptr, nullptr);
    b.section (folder, bus, vocalColour);
    auto* lead = b.audio ("Lead Vocal", 1, { 0.0f, 0.0f }, { "FK EQ", "FK Compressor" });
    auto* leadDoubleLeft = b.audio ("Lead Vocal Double L", 1, { -0.30f, -8.0f }, { "FK EQ", "FK Compressor" });
    auto* leadDoubleRight = b.audio ("Lead Vocal Double R", 1, { 0.30f, -8.0f }, { "FK EQ", "FK Compressor" });
    b.send (lead, reverb, -14.0f);
    b.send (lead, delay, -20.0f);
    b.send (leadDoubleLeft, reverb, -14.0f);
    b.send (leadDoubleRight, reverb, -14.0f);

    if (numBackingVoices > 0)
    {
        // Chor: je Stimme eine Spur und ihre Dopplung, spiegelbildlich im Panorama, auf eigenem Bus.
        auto* backingBus = b.group ("Backing Vocals Bus", vocalColour, nullptr, bus);
        b.section (folder, backingBus, vocalColour);

        for (int voice = 1; voice <= numBackingVoices; ++voice)
        {
            const float pan = 0.35f + 0.25f * static_cast<float> (voice - 1);
            const auto name = "Backing Vocal " + juce::String (voice);
            b.send (b.audio (name, 1, { -pan, -6.0f }), reverb, -10.0f);
            b.send (b.audio (name + " Double", 1, { pan, -6.0f }), reverb, -10.0f);
        }

        b.insert (*backingBus, "FK EQ");
        b.insert (*backingBus, "FK Compressor");
        b.moveIntoFolder (backingBus, folder);
    }

    b.moveIntoFolder (bus, folder);
}

void buildBand (Builder& b)
{
    auto* reverb = b.fx ("Reverb", "FK Reverb");
    auto* delay = b.fx ("Delay", "FK Delay");

    auto* drumFolder = b.folder ("Drums", drumColour);
    auto* drumBus = b.group ("Drums Bus", drumColour, nullptr, nullptr);
    b.section (drumFolder, drumBus, drumColour);
    b.send (b.instrument ("Drums", drumsPlugin, drumColour, { 0.0f, -3.0f }), reverb, -24.0f);
    b.moveIntoFolder (drumBus, drumFolder);

    b.section (nullptr, nullptr, stringColour);
    juce::ignoreUnused (b.audio ("Bass", 1, { 0.0f, -3.0f }, { "FK EQ", "FK Compressor" }));

    // Zwei Gitarren, jede doppelt eingespielt: Take links, Dopplung rechts. Gitarre 1 außen, Gitarre 2 innen.
    auto* guitarFolder = b.folder ("Guitars", guitarColour);
    auto* guitarBus = b.group ("Guitars Bus", guitarColour, nullptr, nullptr);
    b.section (guitarFolder, guitarBus, guitarColour);
    juce::ignoreUnused (b.audio ("Guitar 1 L", 1, { -0.90f, -6.0f }, { rigPlugin }));
    juce::ignoreUnused (b.audio ("Guitar 1 R (Double)", 1, { 0.90f, -6.0f }, { rigPlugin }));
    juce::ignoreUnused (b.audio ("Guitar 2 L", 1, { -0.50f, -6.0f }, { rigPlugin }));
    juce::ignoreUnused (b.audio ("Guitar 2 R (Double)", 1, { 0.50f, -6.0f }, { rigPlugin }));
    b.send (b.audio ("Guitar Solo", 1, { 0.0f, -6.0f }, { rigPlugin }), delay, -16.0f);
    b.moveIntoFolder (guitarBus, guitarFolder);

    addVocals (b, reverb, delay, 2);
}

void buildSongwriter (Builder& b)
{
    auto* reverb = b.fx ("Reverb", "FK Reverb");

    auto* guitarFolder = b.folder ("Acoustic Guitar", guitarColour);
    auto* guitarBus = b.group ("Acoustic Guitar Bus", guitarColour, nullptr, nullptr);
    b.section (guitarFolder, guitarBus, guitarColour);
    juce::ignoreUnused (b.audio ("Guitar Mic Neck", 1, { -0.40f, -3.0f }, { "FK EQ" }));
    juce::ignoreUnused (b.audio ("Guitar Mic Body", 1, { 0.40f, -3.0f }, { "FK EQ" }));
    b.insert (*guitarBus, "FK Compressor");
    b.send (guitarBus, reverb, -16.0f);
    b.moveIntoFolder (guitarBus, guitarFolder);

    b.section (nullptr, nullptr, keysColour);
    b.send (b.instrument ("Piano", grandPlugin, keysColour, { 0.0f, -3.0f }), reverb, -18.0f);

    addVocals (b, reverb, nullptr, 0);
}
} // namespace

FactoryTemplates::FactoryTemplates (Services templateServices)
    : services (templateServices)
{
}

std::vector<FactoryTemplates::Info> FactoryTemplates::getTemplates()
{
    return {
        { orchestraTuttiId, NEEDS_TRANS ("Orchestra (tutti)") },
        { stringOrchestraId, NEEDS_TRANS ("String orchestra") },
        { bandId, NEEDS_TRANS ("Band") },
        { songwriterId, NEEDS_TRANS ("Singer-songwriter") },
    };
}

core::Result<juce::StringArray> FactoryTemplates::build (const juce::String& templateId)
{
    auto* edit = services.project.getEdit();

    if (edit == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("No project is open.").toStdString());

    Builder builder (services);

    if (templateId == orchestraTuttiId)
        buildOrchestraTutti (builder);
    else if (templateId == stringOrchestraId)
        buildStringOrchestra (builder);
    else if (templateId == bandId)
        buildBand (builder);
    else if (templateId == songwriterId)
        buildSongwriter (builder);
    else
        return core::fail (
            core::ErrorCode::notFound,
            plugins::i18n::format (TRANS ("Template not found: {path}"), { { "path", templateId } }).toStdString());

    builder.applyRouting();

    for (const auto& problem : builder.problems)
        juce::Logger::writeToLog ("Vorlage " + templateId + ": " + problem);

    // Der Aufbau ist kein Arbeitsschritt des Nutzers: Verlauf leeren, damit "Rückgängig" die Vorlage nicht zerlegt.
    edit->getUndoManager().clearUndoHistory();
    return builder.missing;
}

} // namespace fk::services
