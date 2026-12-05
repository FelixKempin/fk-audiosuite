#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/PluginCatalog.h"
#include "fk/plugins/ui/ModulePanel.h"
#include "fk/plugins/ui/PanelEditor.h"
#include "fk/ui/InstrumentBrowser.h"
#include "fk/ui/PluginLibraryPanel.h"
#include "fk/ui/PluginManagerWindow.h"

#include <catch2/catch_test_macros.hpp>

#include "ManualShot.h"
#include "ProjectWindowScene.h"

#include <memory>
#include <vector>

// Bilder für docs/manual/instruments-and-effects.md. Ändern sich Plugin-Manager, Instrumenten-Browser
// oder die Oberfläche eines eingebauten Plugins (describePanel), hier die Szenen anpassen und
// tools/manual.py shots laufen lassen (docs/manual/MAINTAINING.md).

using fk::tests::TestEnvironment;
using fk::tests::manual::Callout;
using fk::tests::manual::calloutFor;
using fk::tests::manual::findByTooltip;
using fk::tests::manual::findChild;
using fk::tests::manual::ProjectWindowScene;
using fk::tests::manual::saveShot;

namespace
{
/// Alle Kinder vom Typ T in beliebiger Tiefe, in Kind-Reihenfolge.
template <typename ComponentType>
void collectChildren (juce::Component& parent, std::vector<ComponentType*>& found)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* typed = dynamic_cast<ComponentType*> (child))
            found.push_back (typed);

        collectChildren (*child, found);
    }
}

/// Sichtbares direktes Kind-Label, dessen Text so beginnt (Labels haben keinen Tooltip).
juce::Label& labelStartingWith (juce::Component& parent, const juce::String& textStart)
{
    juce::Label* found = nullptr;

    for (auto* child : parent.getChildren())
        if (auto* label = dynamic_cast<juce::Label*> (child); label != nullptr && label->isVisible())
            if (found == nullptr && label->getText().startsWith (textStart))
                found = label;

    INFO ("Kein sichtbares Label \"" << textStart << "...\"");
    REQUIRE (found != nullptr);
    return *found;
}

/// Sichtbarer Text-Button mit genau dieser Beschriftung, beliebig tief (JUCEs "Options..." hat keinen Tooltip).
juce::TextButton& textButtonNamed (juce::Component& root, const juce::String& text)
{
    std::vector<juce::TextButton*> buttons;
    collectChildren (root, buttons);
    juce::TextButton* found = nullptr;

    for (auto* button : buttons)
        if (found == nullptr && button->isVisible() && button->getButtonText() == text)
            found = button;

    INFO ("Kein sichtbarer Button \"" << text << "\"");
    REQUIRE (found != nullptr);
    return *found;
}

juce::String pluginIdNamed (fk::services::PluginService& plugins, const juce::String& name)
{
    juce::String id;

    for (const auto& plugin : plugins.getAllPlugins())
        if (id.isEmpty() && plugin.name == name)
            id = plugin.id;

    INFO ("Kein Plugin \"" << name << "\"");
    REQUIRE (id.isNotEmpty());
    return id;
}

/// Favoriten und Ausblenden gelten für alle Projekte und stehen in den Engine-Einstellungen der Tests:
/// nach der Szene zurücksetzen, auch wenn ein REQUIRE vorher abbricht.
struct PluginPrefsGuard
{
    fk::services::PluginService& plugins;
    std::vector<juce::String> ids;

    ~PluginPrefsGuard()
    {
        for (const auto& id : ids)
        {
            (void) plugins.setFavourite (id, false);
            (void) plugins.setHidden (id, false);
        }
    }
};

/// Ein Eintrag der Sperrliste für das Bild (rote Zeile im Reiter "Search and Scan"); danach wieder weg.
struct BlocklistGuard
{
    juce::KnownPluginList& list;
    juce::String file;

    BlocklistGuard (juce::KnownPluginList& knownPlugins, juce::String path)
        : list (knownPlugins)
        , file (std::move (path))
    {
        list.addToBlacklist (file);
    }

    ~BlocklistGuard()
    {
        list.removeFromBlacklist (file);
        list.sendSynchronousChangeMessage(); // Tracktion speichert die Liste sofort, nicht erst in der Ereignisschleife
    }

    BlocklistGuard (const BlocklistGuard&) = delete;
    BlocklistGuard& operator= (const BlocklistGuard&) = delete;
};

/// Ein eingebautes Plugin mit seiner Oberfläche, erzeugt wie vom Host (createEditorAndMakeActive).
/// Der Prozessor steht vor dem Editor: Er wird zuletzt abgebaut.
struct PluginPanel
{
    explicit PluginPanel (const juce::String& name)
    {
        for (const auto& description : fk::plugins::PluginCatalog::getDescriptions())
            if (processor == nullptr && description.name == name)
                processor = fk::plugins::PluginCatalog::createInstance (description);

        INFO ("Kein eingebautes Plugin \"" << name << "\"");
        REQUIRE (processor != nullptr);

        auto* created = processor->createEditorAndMakeActive();
        editor.reset (dynamic_cast<fk::plugins::ui::PanelEditor*> (created));
        REQUIRE (editor != nullptr);
    }

    ~PluginPanel()
    {
        if (editor != nullptr)
        {
            processor->editorBeingDeleted (editor.get());
            editor.reset();
        }
    }

    PluginPanel (const PluginPanel&) = delete;
    PluginPanel& operator= (const PluginPanel&) = delete;

    std::unique_ptr<juce::AudioPluginInstance> processor;
    std::unique_ptr<fk::plugins::ui::PanelEditor> editor;
};

/// Oberfläche eines eingebauten Plugins, bereit zum Fotografieren: Jeder Abschnitt (ModulePanel) bekommt
/// seine Nummer in Reihenfolge, wie die Tabelle des Plugins in instruments-and-effects.md §14.
/// Die JUCE-Umgebung steht vor dem Plugin: Sie wird zuletzt abgebaut.
struct PanelShot
{
    PanelShot (const juce::String& pluginName, std::size_t expectedSections)
        : panel (pluginName)
    {
        TestEnvironment::pumpMessages (200); // Statuszeilen und Anzeigen lesen ihren ersten Wert

        std::vector<fk::plugins::ui::ModulePanel*> sections;
        collectChildren (*panel.editor, sections);
        INFO (pluginName << ": Abschnitte im Editor");
        REQUIRE (sections.size() == expectedSections);

        for (std::size_t i = 0; i < sections.size(); ++i)
            callouts.push_back (
                calloutFor (static_cast<int> (i) + 1, *panel.editor, *sections[i], Callout::Placement::inside));
    }

    juce::Component& editor() { return *panel.editor; }

    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    PluginPanel panel;
    std::vector<Callout> callouts;
};

void skipWithoutImageFolder()
{
    if (fk::tests::manual::imageFolder() == juce::File())
        SKIP ("FK_MANUAL_IMAGE_DIR nicht gesetzt");
}
} // namespace

TEST_CASE ("Handbuch: Plugin Manager, Reiter My Plugins", "[manual]")
{
    skipWithoutImageFolder();

    ProjectWindowScene scene;
    auto& plugins = scene.services.plugins;
    const auto compressorId = pluginIdNamed (plugins, "FK Compressor");
    const auto gainId = pluginIdNamed (plugins, "FK Gain");
    PluginPrefsGuard guard { plugins, { compressorId, gainId } };
    REQUIRE (plugins.setFavourite (compressorId, true).has_value());
    REQUIRE (plugins.setHidden (gainId, true).has_value());

    fk::ui::PluginManagerWindow window (plugins);
    auto* tabs = dynamic_cast<juce::TabbedComponent*> (window.getContentComponent());
    REQUIRE (tabs != nullptr);
    tabs->setCurrentTabIndex (0);
    TestEnvironment::pumpMessages (200);

    auto& panel = window.getLibraryPanel();
    REQUIRE (panel.getNumRows() > 0);

    // FIX F-1502 (Suche über die angezeigten Kategorienamen; Bild bleibt gleich)
    // FIX F-1504 (Kategorie-Auswahl zeigt "automatic"; die Zelle sähe anders aus)
    // Nummern wie die Tabelle in instruments-and-effects.md §3.
    saveShot (*tabs,
              "instruments-and-effects/plugin-manager-my-plugins",
              { calloutFor (1, *tabs, tabs->getTabbedButtonBar(), Callout::Placement::inside),
                calloutFor (2, *tabs, findChild<juce::TextEditor> (panel), Callout::Placement::inside),
                calloutFor (3, *tabs, findByTooltip (panel, "Click "), Callout::Placement::inside),
                calloutFor (4, *tabs, findByTooltip (panel, "Category in the plugin menu"), Callout::Placement::inside),
                calloutFor (5, *tabs, labelStartingWith (panel, "Favorites are"), Callout::Placement::inside) });
}

TEST_CASE ("Handbuch: Plugin Manager, Reiter Search and Scan", "[manual]")
{
    skipWithoutImageFolder();

    ProjectWindowScene scene;
    auto& plugins = scene.services.plugins;
    BlocklistGuard blocked (plugins.getKnownPluginList(), "/home/user/.vst3/Broken Example.vst3");

    fk::ui::PluginManagerWindow window (plugins);
    auto* tabs = dynamic_cast<juce::TabbedComponent*> (window.getContentComponent());
    REQUIRE (tabs != nullptr);
    tabs->setCurrentTabIndex (1);
    TestEnvironment::pumpMessages (300);

    auto* list = dynamic_cast<juce::PluginListComponent*> (tabs->getTabContentComponent (1));
    REQUIRE (list != nullptr);
    REQUIRE (list->isVisible());

    // FIX F-1501 (FK-Plugins in dieser Liste; nach dem Fix fehlen sie oder sind geschützt)
    // FIX F-1502 (Kategorie-Spalte zeigt interne deutsche Namen und FK Trim)
    // Nummern wie die Tabelle in instruments-and-effects.md §4.
    saveShot (*tabs,
              "instruments-and-effects/plugin-manager-search-scan",
              { calloutFor (1, *tabs, tabs->getTabbedButtonBar(), Callout::Placement::inside),
                calloutFor (2, *tabs, findChild<juce::TableListBox> (*list), Callout::Placement::inside),
                calloutFor (3, *tabs, textButtonNamed (*list, "Options..."), Callout::Placement::inside) });
}

TEST_CASE ("Handbuch: Instrumenten-Browser mit nummerierten Elementen", "[manual]")
{
    skipWithoutImageFolder();

    ProjectWindowScene scene;
    auto& plugins = scene.services.plugins;
    auto& library = scene.services.library;
    const auto synthId = pluginIdNamed (plugins, "FK Synth");
    PluginPrefsGuard guard { plugins, { synthId } };
    REQUIRE (library.setFavourite ("plugin:" + synthId, true).has_value());
    REQUIRE (library.addTag ("plugin:" + synthId, "Pads").has_value());

    fk::ui::InstrumentBrowser browser (library);
    browser.setSize (900, 240);
    browser.refresh();
    TestEnvironment::pumpMessages (200);
    REQUIRE (! browser.getItems().empty());

    auto& list = findChild<juce::ListBox> (browser);
    list.selectRow (0);
    TestEnvironment::pumpMessages (100);

    // FIX F-1508 (Platzhalter der Suche)
    // Nummern wie die Tabelle in instruments-and-effects.md §6.
    saveShot (browser,
              "instruments-and-effects/instrument-browser",
              { calloutFor (1, browser, findChild<juce::TextEditor> (browser), Callout::Placement::above),
                calloutFor (2, browser, findByTooltip (browser, "Filter by tag"), Callout::Placement::above),
                calloutFor (3, browser, findByTooltip (browser, "Show favorites only"), Callout::Placement::above),
                calloutFor (4, browser, findByTooltip (browser, "New track with the selected entry"), Callout::Placement::above),
                calloutFor (5, browser, findByTooltip (browser, "Content Manager: download"), Callout::Placement::above),
                calloutFor (6, browser, list, Callout::Placement::inside) });
}

// Eingebaute Plugins: je ein Bild der Oberfläche, Abschnitte nummeriert (instruments-and-effects.md §14).

TEST_CASE ("Handbuch: Oberfläche FK Synth", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Synth", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-synth", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Sampler", "[manual]")
{
    skipWithoutImageFolder();
    // FIX F-1509 (Fehler beim Laden sichtbar; die Statuszeile ohne Datei bleibt gleich)
    PanelShot shot ("FK Sampler", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-sampler", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK EQ", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK EQ", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-eq", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Compressor", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Compressor", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-compressor", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Limiter", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Limiter", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-limiter", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Gate", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Gate", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-gate", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Distortion", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Distortion", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-distortion", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Delay", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Delay", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-delay", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Reverb", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Reverb", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-reverb", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Gain", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Gain", 1);
    saveShot (shot.editor(), "instruments-and-effects/fk-gain", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Transpose", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Transpose", 1);
    saveShot (shot.editor(), "instruments-and-effects/fk-transpose", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Chord", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Chord", 1);
    saveShot (shot.editor(), "instruments-and-effects/fk-chord", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Arpeggiator", "[manual]")
{
    skipWithoutImageFolder();
    // FIX F-1510 (Reihenfolge der Notenwerte im Menü; das Bild zeigt nur den gewählten Wert)
    PanelShot shot ("FK Arpeggiator", 1);
    saveShot (shot.editor(), "instruments-and-effects/fk-arpeggiator", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Graphic EQ 10", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Graphic EQ 10", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-graphic-eq-10", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Graphic EQ 30", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Graphic EQ 30", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-graphic-eq-30", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Dynamic EQ", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Dynamic EQ", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-dynamic-eq", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Tube Compressor", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Tube Compressor", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-tube-compressor", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Multiband Compressor", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Multiband Compressor", 6);
    saveShot (shot.editor(), "instruments-and-effects/fk-multiband-compressor", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Expander", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Expander", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-expander", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK De-Esser", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK De-Esser", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-de-esser", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Transient Shaper", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Transient Shaper", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-transient-shaper", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Clipper", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Clipper", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-clipper", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Mass", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Mass", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-mass", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Channel Strip", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Channel Strip", 7);
    saveShot (shot.editor(), "instruments-and-effects/fk-channel-strip", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Tape", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Tape", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-tape", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Bitcrusher", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Bitcrusher", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-bitcrusher", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Tube Delay", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Tube Delay", 4);
    saveShot (shot.editor(), "instruments-and-effects/fk-tube-delay", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Convolution Reverb", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Convolution Reverb", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-convolution-reverb", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Chorus", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Chorus", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-chorus", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Flanger", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Flanger", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-flanger", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Phaser", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Phaser", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-phaser", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Tremolo", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Tremolo", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-tremolo", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Rotary", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Rotary", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-rotary", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Pitch Shifter", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Pitch Shifter", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-pitch-shifter", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Auto Filter", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Auto Filter", 5);
    saveShot (shot.editor(), "instruments-and-effects/fk-auto-filter", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Stereo Enhancer", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Stereo Enhancer", 3);
    saveShot (shot.editor(), "instruments-and-effects/fk-stereo-enhancer", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Tuner", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Tuner", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-tuner", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Meter", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Meter", 4);
    saveShot (shot.editor(), "instruments-and-effects/fk-meter", shot.callouts);
}

TEST_CASE ("Handbuch: Oberfläche FK Test Generator", "[manual]")
{
    skipWithoutImageFolder();
    PanelShot shot ("FK Test Generator", 2);
    saveShot (shot.editor(), "instruments-and-effects/fk-test-generator", shot.callouts);
}

// Hilfe beim Schreiben von §14: gibt für jedes eingebaute Plugin die Tabelle seiner Bedienelemente
// als Markdown aus (Abschnitte, Namen, Bereiche, Standardwerte, Tooltips), direkt aus describePanel()
// und den Parametern. Läuft nur mit FK_MANUAL_DUMP=<Datei>; das Ergebnis ist Rohstoff, kein fertiger Text.
TEST_CASE ("Handbuch: Tabellen der eingebauten Plugins ausgeben", "[manual]")
{
    const auto target = juce::SystemStats::getEnvironmentVariable ("FK_MANUAL_DUMP", {});

    if (target.isEmpty())
        SKIP ("FK_MANUAL_DUMP nicht gesetzt");

    const juce::ScopedJuceInitialiser_GUI juceInitialiser;
    juce::String out;

    for (const auto& description : fk::plugins::PluginCatalog::getDescriptions())
    {
        const auto processor = fk::plugins::PluginCatalog::createInstance (description);
        auto* plugin = dynamic_cast<fk::plugins::InternalPlugin*> (processor.get());

        if (plugin == nullptr)
            continue;

        const auto findParameter = [&] (const juce::String& id) -> juce::AudioProcessorParameter*
        {
            for (auto* parameter : processor->getParameters())
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter); withId != nullptr && withId->paramID == id)
                    return parameter;

            return nullptr;
        };
        const auto valueText = [] (juce::AudioProcessorParameter& parameter, float normalised)
        {
            auto text = parameter.getText (normalised, 64).trim();
            const auto unit = parameter.getLabel();
            return unit.isNotEmpty() && ! text.endsWith (unit) ? text + " " + unit : text;
        };

        out << "\n### " << description.name << "  (" << description.category << ", latency "
            << processor->getLatencySamples() << ")\n\n";
        out << "| # | Section | Control | Range | Default | What it does |\n|---|---|---|---|---|---|\n";
        int number = 0;

        for (const auto& section : plugin->describePanel().sections)
        {
            ++number;
            bool first = true;
            const auto row = [&] (const juce::String& control, const juce::String& range, const juce::String& standard, const juce::String& what)
            {
                out << "| " << (first ? juce::String (number) : juce::String()) << " | " << (first ? "**" + section.title + "**" : juce::String())
                    << " | " << control << " | " << range << " | " << standard << " | " << what << " |\n";
                first = false;
            };

            const auto parameterRow = [&] (const juce::String& id, const juce::String& label, const juce::String& tooltip)
            {
                auto* parameter = findParameter (id);

                if (parameter == nullptr)
                    return;

                const bool isSwitch = dynamic_cast<juce::AudioParameterBool*> (parameter) != nullptr;
                juce::String range;

                if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (parameter))
                    range = "**" + choice->choices.joinIntoString ("**, **") + "**";
                else if (isSwitch)
                    range = "on/off";
                else
                    range = valueText (*parameter, 0.0f) + " to " + valueText (*parameter, 1.0f);

                const auto standard = isSwitch ? juce::String (parameter->getDefaultValue() > 0.5f ? "on" : "off")
                                               : valueText (*parameter, parameter->getDefaultValue());
                row ("**" + (label.isNotEmpty() ? label : parameter->getName (64)) + "**", range, standard, tooltip.isNotEmpty() ? "*" + tooltip + "*" : juce::String());
            };

            if (section.scene != nullptr)
            {
                row ("Graph", "-", "-", "(scene)");

                for (const auto& id : section.sceneParameterIds)
                    parameterRow (id, {}, {});
            }

            for (const auto& control : section.controls)
            {
                if (control.kind != fk::plugins::ui::Control::Kind::parameter)
                {
                    row ("**" + control.label + "** (display)", "-", "-", "");
                    continue;
                }

                parameterRow (control.parameterId, control.label, control.tooltip);
            }
        }
    }

    // Dazu alle Parameter mit Kennung und Wertebereich (Rohstoff für Werks-Presets).
    juce::String ids;

    for (const auto& description : fk::plugins::PluginCatalog::getDescriptions())
    {
        const auto processor = fk::plugins::PluginCatalog::createInstance (description);

        for (auto* parameter : processor->getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            {
                const auto range = ranged->getNormalisableRange();
                ids << description.name << "|" << ranged->paramID << "|" << range.start << "|" << range.end << "|"
                    << ranged->convertFrom0to1 (ranged->getDefaultValue());

                if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (parameter))
                    ids << "|" << choice->choices.joinIntoString (",");

                ids << "\n";
            }
    }

    REQUIRE (juce::File (target + ".ids").replaceWithText (ids));
    REQUIRE (juce::File (target).replaceWithText (out));
}
