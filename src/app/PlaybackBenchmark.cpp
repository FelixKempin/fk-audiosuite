#include "PlaybackBenchmark.h"

#include "fk/engine/EngineContext.h"
#include "fk/services/ProjectService.h"
#include "fk/services/TransportService.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <iostream>
#include <vector>

#if JUCE_LINUX
 #include <unistd.h>
#endif

namespace fk::app
{

namespace
{
constexpr int tickMilliseconds = 250;
constexpr double warmUpSeconds = 3.0; // Plugins laden Faltungen und Samples nach: nicht mitmessen
} // namespace

PlaybackBenchmark::PlaybackBenchmark (engine::EngineContext& engineContextToUse,
                                      services::ProjectService& projectServiceToUse,
                                      services::TransportService& transportServiceToUse,
                                      std::function<void()> onFinishedToUse)
    : engineContext (engineContextToUse),
      projectService (projectServiceToUse),
      transportService (transportServiceToUse),
      onFinished (std::move (onFinishedToUse))
{
}

PlaybackBenchmark::~PlaybackBenchmark()
{
    stopTimer();
}

bool PlaybackBenchmark::start (const juce::String&)
{
    const auto arguments = juce::JUCEApplicationBase::getCommandLineParameterArray();
    const int flag = arguments.indexOf ("--bench-playback");

    if (flag < 0 || flag + 1 >= arguments.size())
    {
        std::cout << "Aufruf: --bench-playback <Projekt.tracktionedit> [Sekunden] [Startsekunde]\n";
        return false;
    }

    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (arguments[flag + 1].unquoted());
    seconds = flag + 2 < arguments.size() ? std::max (1.0, arguments[flag + 2].getDoubleValue()) : 20.0;
    const double startSeconds = flag + 3 < arguments.size() ? arguments[flag + 3].getDoubleValue() : 0.0;

    if (const auto opened = projectService.openProject (file); ! opened)
    {
        std::cout << "Projekt nicht geöffnet: " << opened.error().message << '\n';
        return false;
    }

    auto& deviceManager = engineContext.getDeviceManager();
    std::cout << "Projekt: " << file.getFullPathName() << '\n'
              << "Audio: " << deviceManager.getSampleRate() << " Hz, Block " << deviceManager.getBlockSize()
              << ", Kerne im System: " << juce::SystemStats::getNumCpus()
              << ", Kerne für Audio: " << engineContext.getEngine().getEngineBehaviour().getNumberOfCPUsToUseForAudio()
              << '\n';

    transportService.setPositionSeconds (startSeconds);
    transportService.play();
    warmUpTicks = juce::roundToInt (warmUpSeconds * 1000.0 / tickMilliseconds);
    startTimer (tickMilliseconds);
    return true;
}

void PlaybackBenchmark::timerCallback()
{
    ++ticks;

    if (! measuring)
    {
        if (ticks < warmUpTicks)
            return;

        measuring = true;
        ticks = 0;
        xrunsAtStart = engineContext.getDeviceManager().deviceManager.getXRunCount();
        threadSecondsAtStart = readThreadSeconds();
        return;
    }

    const float load = engineContext.getDeviceManager().getCpuUsage();
    loadSum += load;
    loadMax = std::max (loadMax, load);
    ++loadSamples;

    if (ticks * tickMilliseconds >= juce::roundToInt (seconds * 1000.0))
    {
        stopTimer();
        report();
        transportService.stop();

        if (onFinished)
            onFinished();
    }
}

void PlaybackBenchmark::report()
{
    const double measured = ticks * tickMilliseconds / 1000.0;
    std::cout << "Gemessen: " << measured << " s Wiedergabe\n"
              << "DSP-Last (Audio-Callback): Mittel " << juce::roundToInt (100.0f * loadSum / std::max (1, loadSamples))
              << " %, Spitze " << juce::roundToInt (100.0f * loadMax) << " %\n"
              << "Aussetzer (Xruns): " << engineContext.getDeviceManager().deviceManager.getXRunCount() - xrunsAtStart << '\n';

    std::vector<std::pair<double, int>> busiest;
    double total = 0.0;

    for (const auto& [threadId, secondsNow] : readThreadSeconds())
    {
        const auto before = threadSecondsAtStart.find (threadId);
        const double used = secondsNow - (before != threadSecondsAtStart.end() ? before->second : 0.0);
        total += used;

        if (used > 0.005 * measured)
            busiest.emplace_back (used, threadId);
    }

    if (busiest.empty())
        return;

    std::sort (busiest.rbegin(), busiest.rend());
    std::cout << "Last je Thread (% eines Kerns), gesamt " << juce::roundToInt (100.0 * total / measured) << " %:\n";

    for (const auto& [used, threadId] : busiest)
        std::cout << "  " << juce::String (100.0 * used / measured, 1).paddedLeft (' ', 6) << "  " << describeThread (threadId)
                  << '\n';
}

std::map<int, double> PlaybackBenchmark::readThreadSeconds()
{
    std::map<int, double> result;

   #if JUCE_LINUX
    const double ticksPerSecond = static_cast<double> (sysconf (_SC_CLK_TCK));

    for (const auto& task : juce::File ("/proc/self/task").findChildFiles (juce::File::findDirectories, false))
    {
        // Hinter dem Namen in Klammern: Feld 14 = utime, 15 = stime (in Ticks), gezählt ab Feld 3.
        const auto stat = task.getChildFile ("stat").loadFileAsString();
        const auto fields = juce::StringArray::fromTokens (stat.fromLastOccurrenceOf (")", false, false).trim(), " ", {});

        if (fields.size() > 12)
            result[task.getFileName().getIntValue()] = (fields[11].getDoubleValue() + fields[12].getDoubleValue()) / ticksPerSecond;
    }
   #endif

    return result;
}

juce::String PlaybackBenchmark::describeThread (int threadId)
{
    const juce::File task ("/proc/self/task/" + juce::String (threadId));
    const auto stat = task.getChildFile ("stat").loadFileAsString();
    const auto fields = juce::StringArray::fromTokens (stat.fromLastOccurrenceOf (")", false, false).trim(), " ", {});

    // Feld 40 = Echtzeit-Priorität, 41 = Scheduling-Klasse (0 normal, 1 FIFO, 2 Round Robin).
    const int priority = fields.size() > 38 ? fields[37].getIntValue() : 0;
    const int policy = fields.size() > 39 ? fields[38].getIntValue() : 0;
    const auto scheduling = policy == 0 ? juce::String ("normal") : "Echtzeit " + juce::String (priority);

    return task.getChildFile ("comm").loadFileAsString().trim() + " [" + juce::String (threadId) + ", " + scheduling + "]";
}

} // namespace fk::app
