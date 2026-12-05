#pragma once

#include <juce_core/juce_core.h>

#include <utility>
#include <vector>

namespace fk::plugins
{

/// Ein Werks-Preset: Name und die Parameter, die vom Normalzustand abweichen (Kennung, Wert in
/// der Einheit des Parameters; bei Auswahllisten der Index, bei Schaltern 0 oder 1).
struct FactoryPreset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;
};

/// Die Werks-Presets eines eingebauten Plugins nach seinem Namen ("FK Compressor"); leer, wenn
/// es keine hat. Das erste Programm jedes Plugins ist immer "Default" (alle Regler im
/// Normalzustand) und steht nicht in dieser Liste.
[[nodiscard]] std::vector<FactoryPreset> factoryPresetsFor (const juce::String& pluginName);

} // namespace fk::plugins
