#include "fk/ui/PluginMenu.h"

#include <array>
#include <map>

namespace fk::ui
{

namespace
{
juce::String displayName (const services::PluginInfo& plugin)
{
    return plugin.format == "FK" ? plugin.name : plugin.name + "  (" + plugin.format + ")";
}

/// Die FK-Produkt-Plugins (mitgeliefert oder selbst installiert), in der Reihenfolge des Brand-Kits.
constexpr std::array<const char*, 5> fkProducts { "FK Rig", "FK Drums", "FK Grand", "FK Wave", "FK Orchestra" };

/// a < b für Versionen wie "1.3.0" und "1.10" (Teil für Teil als Zahl; fehlende Teile zählen als 0).
bool versionLess (const juce::String& a, const juce::String& b)
{
    const auto partsA = juce::StringArray::fromTokens (a, ".", {});
    const auto partsB = juce::StringArray::fromTokens (b, ".", {});

    for (int index = 0; index < juce::jmax (partsA.size(), partsB.size()); ++index)
    {
        const int valueA = index < partsA.size() ? partsA[index].getIntValue() : 0;
        const int valueB = index < partsB.size() ? partsB[index].getIntValue() : 0;

        if (valueA != valueB)
            return valueA < valueB;
    }

    return false;
}
} // namespace

juce::PopupMenu buildPluginMenu (const std::vector<services::PluginInfo>& plugins, int firstId)
{
    juce::PopupMenu menu;

    if (plugins.empty())
    {
        menu.addItem (-1, TRANS ("No plugins found (Plugin Manager: Search and Scan)"), false);
        return menu;
    }

    bool anyFavourite = false;

    for (std::size_t i = 0; i < plugins.size(); ++i)
        if (plugins[i].favourite)
        {
            if (! anyFavourite)
                menu.addSectionHeader (TRANS ("Favorites"));

            anyFavourite = true;
            menu.addItem (firstId + static_cast<int> (i), displayName (plugins[i]));
        }

    if (anyFavourite)
        menu.addSeparator();

    // FK Plugins: die eigenen Produkte ganz oben in einer Gruppe, nicht unter ihrem Hersteller versteckt. Liegt
    // ein Produkt mehrfach vor (mitgeliefert und selbst installiert), steht hier die neueste Version; alle
    // Fassungen bleiben unter "By vendor" und im Plugin-Manager erreichbar.
    juce::PopupMenu fkMenu;

    for (const auto* product : fkProducts)
    {
        int newest = -1;

        for (std::size_t i = 0; i < plugins.size(); ++i)
            if (plugins[i].format != "FK" && plugins[i].name == product
                && (newest < 0 || versionLess (plugins[static_cast<std::size_t> (newest)].version, plugins[i].version)))
                newest = static_cast<int> (i);

        if (newest >= 0)
            fkMenu.addItem (firstId + newest, plugins[static_cast<std::size_t> (newest)].name
                                                  + (plugins[static_cast<std::size_t> (newest)].version.isNotEmpty()
                                                         ? "  " + plugins[static_cast<std::size_t> (newest)].version
                                                         : juce::String()));
    }

    if (fkMenu.getNumItems() > 0)
    {
        menu.addSubMenu (TRANS ("FK Plugins"), fkMenu);
        menu.addSeparator();
    }

    // Kategorien in fester Reihenfolge, leere fallen weg.
    for (const auto& group : services::PluginService::getGroupNames())
    {
        juce::PopupMenu groupMenu;

        for (std::size_t i = 0; i < plugins.size(); ++i)
            if (plugins[i].group == group)
                groupMenu.addItem (firstId + static_cast<int> (i), displayName (plugins[i]));

        if (groupMenu.getNumItems() > 0)
            menu.addSubMenu (services::PluginService::getGroupDisplayName (group), groupMenu);
    }

    std::map<juce::String, juce::PopupMenu> vendors;

    for (std::size_t i = 0; i < plugins.size(); ++i)
    {
        const auto vendor = plugins[i].manufacturer.isNotEmpty() ? plugins[i].manufacturer : TRANS ("No vendor");
        vendors[vendor].addItem (firstId + static_cast<int> (i), displayName (plugins[i]));
    }

    juce::PopupMenu byVendor;

    for (auto& [vendor, vendorMenu] : vendors)
        byVendor.addSubMenu (vendor, vendorMenu);

    menu.addSeparator();
    menu.addSubMenu (TRANS ("By vendor"), byVendor);
    return menu;
}

} // namespace fk::ui
