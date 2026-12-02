#include "BakeBenchmark.h"

#include "fk/services/BakeService.h"
#include "fk/services/ProjectService.h"

#include <iostream>

namespace fk::app
{

bool runBakeBenchmark (services::ProjectService& projectService,
                       services::BakeService& bakeService,
                       const juce::StringArray& arguments)
{
    const int flag = arguments.indexOf ("--bench-bake");

    if (flag < 0 || flag + 1 >= arguments.size())
    {
        std::cout << "Aufruf: --bench-bake <Projekt.tracktionedit> [Spurname]\n";
        return false;
    }

    const auto original = juce::File::getCurrentWorkingDirectory().getChildFile (arguments[flag + 1].unquoted());
    const auto nameFilter = flag + 2 < arguments.size() ? arguments[flag + 2].unquoted() : juce::String();

    // Bake verändert das Projekt und schreibt Dateien in dessen Ordner: auf einer Kopie arbeiten.
    const auto copyFolder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getNonexistentChildFile ("fk-bench-bake", {}, false);

    if (! original.existsAsFile() || ! original.getParentDirectory().copyDirectoryTo (copyFolder))
    {
        std::cout << "Projekt nicht kopiert: " << original.getFullPathName() << '\n';
        return false;
    }

    const auto file = copyFolder.getChildFile (original.getFileName());

    if (const auto opened = projectService.openProject (file); ! opened)
    {
        std::cout << "Projekt nicht geöffnet: " << opened.error().message << '\n';
        copyFolder.deleteRecursively();
        return false;
    }

    std::cout << "Projekt: " << original.getFullPathName() << " (Kopie in " << copyFolder.getFullPathName() << ")\n"
              << "Spur | Länge (s) | Bake (s) | Bake/Länge\n";

    for (auto* track : tracktion::getAudioTracks (*projectService.getEdit()))
    {
        if (nameFilter.isNotEmpty() && ! track->getName().containsIgnoreCase (nameFilter))
            continue;

        if (! bakeService.getBakeState (*track).canBakeInserts)
            continue;

        const double length = track->getLength().inSeconds();
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto baked = bakeService.bakeInserts (*track);
        const double seconds = (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;

        std::cout << track->getName() << " | " << juce::String (length, 1) << " | ";

        if (baked)
            std::cout << juce::String (seconds, 1) << " | " << juce::String (length > 0.0 ? seconds / length : 0.0, 2) << '\n';
        else
            std::cout << "nicht gebacken: " << baked.error().message << '\n';
    }

    projectService.closeProject();
    copyFolder.deleteRecursively();
    return true;
}

} // namespace fk::app
