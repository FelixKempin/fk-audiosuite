#include "fk/plugins/FactoryPresets.h"

#include "fk/plugins/PluginCatalog.h"

#include <juce_events/juce_events.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE ("Werks-Presets: jedes Plugin hat welche, jede Kennung und jeder Wert stimmt", "[plugins][presets]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;

    // Ohne Presets: nichts einzustellen (Meter), braucht eine Datei (Sampler) oder gehört zum Kanal (Trim).
    const juce::StringArray without { "FK Meter", "FK Sampler", "FK Trim" };

    for (const auto& description : fk::plugins::PluginCatalog::getDescriptions())
    {
        INFO (description.name);
        const auto plugin = fk::plugins::PluginCatalog::createInstance (description);
        REQUIRE (plugin != nullptr);

        // Der Hall bringt seine Programme selbst mit.
        if (description.name == "FK Reverb")
        {
            CHECK (plugin->getNumPrograms() >= 10);
            continue;
        }

        const auto presets = fk::plugins::factoryPresetsFor (description.name);

        if (without.contains (description.name))
        {
            CHECK (presets.empty());
            CHECK (plugin->getNumPrograms() == 1);
            continue;
        }

        CHECK (presets.size() >= 3);
        REQUIRE (plugin->getNumPrograms() == static_cast<int> (presets.size()) + 1);
        CHECK (plugin->getProgramName (0).isNotEmpty());

        const auto find = [&plugin] (const juce::String& id) -> juce::RangedAudioParameter*
        {
            for (auto* parameter : plugin->getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
                    ranged != nullptr && ranged->paramID == id)
                    return ranged;

            return nullptr;
        };

        for (std::size_t i = 0; i < presets.size(); ++i)
        {
            INFO (presets[i].name);
            CHECK (presets[i].name.isNotEmpty());
            CHECK (plugin->getProgramName (static_cast<int> (i) + 1) == presets[i].name);
            plugin->setCurrentProgram (static_cast<int> (i) + 1);
            CHECK (plugin->getCurrentProgram() == static_cast<int> (i) + 1);

            for (const auto& [id, value] : presets[i].values)
            {
                INFO (id << " = " << value);
                auto* parameter = find (id);
                REQUIRE (parameter != nullptr);
                const auto range = parameter->getNormalisableRange();
                CHECK (value >= range.start - 1.0e-4f);
                CHECK (value <= range.end + 1.0e-4f);
                // Der Wert kommt an (auf die Rasterung des Parameters gerundet).
                const float step = range.interval > 0.0f ? range.interval : (range.end - range.start) * 1.0e-3f;
                CHECK (parameter->convertFrom0to1 (parameter->getValue()) == Catch::Approx (value).margin (step));
            }
        }

        // Programm 0 stellt den Normalzustand wieder her.
        plugin->setCurrentProgram (0);

        for (auto* parameter : plugin->getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
                ranged != nullptr && ranged->paramID != "sidechain")
                CHECK (ranged->getValue() == Catch::Approx (ranged->getDefaultValue()).margin (1.0e-6));
    }
}

TEST_CASE ("Werks-Presets lassen den externen Sidechain, wie er ist", "[plugins][presets]")
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;

    for (const auto& description : fk::plugins::PluginCatalog::getDescriptions())
        if (description.name == "FK Compressor")
        {
            const auto plugin = fk::plugins::PluginCatalog::createInstance (description);

            for (auto* parameter : plugin->getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
                    ranged != nullptr && ranged->paramID == "sidechain")
                {
                    ranged->setValueNotifyingHost (1.0f);
                    plugin->setCurrentProgram (2);
                    CHECK (ranged->getValue() == 1.0f);
                    plugin->setCurrentProgram (0);
                    CHECK (ranged->getValue() == 1.0f);
                }
        }
}
