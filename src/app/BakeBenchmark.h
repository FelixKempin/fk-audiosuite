#pragma once

#include <juce_core/juce_core.h>

namespace fk::services
{
class ProjectService;
class BakeService;
} // namespace fk::services

namespace fk::app
{

/// "--bench-bake <Projekt> [Spurname]": backt ohne Oberfläche die Inserts jeder Spur (oder nur der
/// Spuren, deren Name den Text enthält) und gibt je Spur aus, wie lange das gedauert hat. Gearbeitet
/// wird auf einer Kopie des Projektordners im Temp-Verzeichnis; das Original bleibt unberührt.
/// Liefert false, wenn sich das Projekt nicht kopieren oder öffnen lässt.
[[nodiscard]] bool runBakeBenchmark (services::ProjectService& projectService,
                                     services::BakeService& bakeService,
                                     const juce::StringArray& arguments);

} // namespace fk::app
