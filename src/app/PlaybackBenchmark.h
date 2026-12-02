#pragma once

#include <juce_events/juce_events.h>

#include <functional>
#include <map>
#include <memory>

namespace fk::engine
{
class EngineContext;
}

namespace fk::services
{
class ProjectService;
class TransportService;
} // namespace fk::services

namespace fk::app
{

/// "--bench-playback <Projekt> [Sekunden] [Startsekunde]": spielt ein Projekt ohne Oberfläche ab und
/// gibt aus, wie stark der Audio-Callback ausgelastet ist und wie sich die Rechenzeit auf die Threads
/// verteilt. Damit lässt sich prüfen, ob die Engine die Spuren wirklich auf mehrere Kerne verteilt.
/// Die Last je Thread gibt es nur unter Linux (/proc); die DSP-Last überall.
class PlaybackBenchmark final : private juce::Timer
{
public:
    PlaybackBenchmark (engine::EngineContext& engineContext,
                       services::ProjectService& projectService,
                       services::TransportService& transportService,
                       std::function<void()> onFinished);
    ~PlaybackBenchmark() override;

    /// Liest Projekt, Dauer und Startposition aus der Kommandozeile und startet die Wiedergabe.
    /// false: Projekt fehlt oder lässt sich nicht öffnen (Grund steht auf der Konsole).
    [[nodiscard]] bool start (const juce::String& commandLine);

private:
    void timerCallback() override;
    void report();

    /// Verbrauchte Rechenzeit je Thread dieses Prozesses in Sekunden (leer außerhalb von Linux).
    [[nodiscard]] static std::map<int, double> readThreadSeconds();
    [[nodiscard]] static juce::String describeThread (int threadId);

    engine::EngineContext& engineContext;
    services::ProjectService& projectService;
    services::TransportService& transportService;
    std::function<void()> onFinished;

    std::map<int, double> threadSecondsAtStart;
    double seconds = 20.0;
    int ticks = 0;
    int warmUpTicks = 0;
    float loadSum = 0.0f;
    float loadMax = 0.0f;
    int loadSamples = 0;
    int xrunsAtStart = 0;
    bool measuring = false;
};

} // namespace fk::app
