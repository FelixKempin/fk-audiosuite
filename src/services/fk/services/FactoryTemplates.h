#pragma once

#include "fk/core/Result.h"
#include "fk/services/ExpressionMapService.h"
#include "fk/services/MixerService.h"
#include "fk/services/PluginService.h"
#include "fk/services/ProjectService.h"
#include "fk/services/SendService.h"
#include "fk/services/TrackService.h"

#include <vector>

namespace fk::services
{

/// Mitgelieferte Startpunkte für neue Projekte: Orchester (Tutti-Besetzung mit FK Orchestra, Ordner und
/// Gruppen je Sektion), Streichorchester, Band (FK Drums, Bass, Gitarren über FK Rig mit Dopplungen,
/// Gesang mit Dopplungen und Chor) und Singer-Songwriter. Die Vorlagen sind Bauanleitungen, keine
/// Dateien: build() legt Spuren, Instrumente, Effekte und Routing über die Services im offenen Projekt
/// an, mit den Plugins, die auf diesem Rechner installiert sind. Fehlt ein Plugin, entsteht die Spur
/// ohne es, und das Ergebnis nennt, was fehlt. Wer eine Vorlage anpassen will, speichert das Projekt
/// danach als eigene Vorlage (TemplateService).
class FactoryTemplates final
{
public:
    /// Eine mitgelieferte Vorlage für das Menü "Neu".
    struct Info
    {
        juce::String id;   ///< stabile Kennung ("orchestra-tutti"), nie übersetzt
        juce::String name; ///< Anzeigename, englisch; beim Anzeigen juce::translate
    };

    /// Alle Services, die der Aufbau braucht (CODING_GUIDELINES.md §9).
    struct Services
    {
        ProjectService& project;
        TrackService& tracks;
        MixerService& mixer;
        PluginService& plugins;
        SendService& sends;
        ExpressionMapService& expressionMaps;
    };

    explicit FactoryTemplates (Services services);

    [[nodiscard]] static std::vector<Info> getTemplates();

    /// Baut die Vorlage in das offene Projekt (gedacht für ein leeres). Liefert die Namen der Plugins,
    /// die fehlten (leer = alles da). Der Aufbau lässt sich nicht einzeln rückgängig machen: Der
    /// Bearbeitungsverlauf beginnt danach neu.
    [[nodiscard]] core::Result<juce::StringArray> build (const juce::String& templateId);

private:
    Services services;
};

} // namespace fk::services
