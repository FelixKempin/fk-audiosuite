// Echtzeit-Priorität für die Audio-Helfer-Threads unter Linux, ohne dass der Nutzer etwas einrichtet.
//
// Tracktion verteilt die Spuren auf Helfer-Threads und will ihnen mit pthread_setschedparam
// Echtzeit-Priorität geben (tracktion_graph/utilities/tracktion_Threads.cpp). Auf einem üblichen
// Desktop darf ein Programm das nicht (RLIMIT_RTPRIO = 0): Der Aufruf scheitert still, die Helfer
// laufen mit normaler Priorität und werden von Oberfläche und anderen Programmen verdrängt. Dann
// wartet der Audio-Thread auf sie und der Ton reißt ab.
//
// Lösung: Die CMakeLists.txt daneben leitet den Aufruf in genau dieser einen Quelldatei auf
// fk_pthread_setschedparam um. Scheitert der normale Weg an fehlender Berechtigung, bittet die
// Funktion den Dienst rtkit (org.freedesktop.RealtimeKit1) um Echtzeit für den Thread. Denselben Weg
// geht PipeWire für seinen Audio-Thread. rtkit läuft auf den gängigen Distributionen ohne Zutun.
//
// libdbus wird zur Laufzeit geladen, nicht gelinkt (wie libcurl und libmp3lame): Fehlt sie oder
// rtkit, bleibt alles wie zuvor.
//
// Bedingung von rtkit: Der Prozess begrenzt, wie lange ein Echtzeit-Thread am Stück rechnen darf
// (RLIMIT_RTTIME, 200 ms). Rechnet ein Echtzeit-Thread länger ohne Pause, beendet der Kernel das
// Programm. Unter JACK/PipeWire gilt diese Grenze ohnehin schon für den Audio-Thread.

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

#include <dlfcn.h>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <unistd.h>

namespace
{
constexpr std::uint32_t rtkitPriority = 15;       // unter dem Audio-Thread von PipeWire (20), rtkit erlaubt bis 20
constexpr rlim_t rtkitMaxRealtimeMicros = 200000; // Vorgabe von rtkit (RTTimeUSecMax)

std::atomic<int> numGranted { 0 };
std::atomic<int> numRefused { 0 };

/// Die wenigen Funktionen aus libdbus, die ein Methodenaufruf braucht.
struct DBus
{
    using Connection = void;
    using Message = void;

    Connection* (*busGetPrivate) (int busType, void* error) = nullptr;
    void (*setExitOnDisconnect) (Connection*, unsigned int) = nullptr;
    Message* (*newMethodCall) (const char* destination, const char* path, const char* interface, const char* method) = nullptr;
    unsigned int (*appendArgs) (Message*, int firstType, ...) = nullptr;
    Message* (*sendWithReplyAndBlock) (Connection*, Message*, int timeoutMilliseconds, void* error) = nullptr;
    void (*messageUnref) (Message*) = nullptr;

    Connection* connection = nullptr;

    bool open()
    {
        auto* library = dlopen ("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);

        if (library == nullptr)
            return false;

        const auto load = [library] (auto& function, const char* name)
        {
            function = reinterpret_cast<std::remove_reference_t<decltype (function)>> (dlsym (library, name));
            return function != nullptr;
        };

        if (! (load (busGetPrivate, "dbus_bus_get_private") && load (setExitOnDisconnect, "dbus_connection_set_exit_on_disconnect")
               && load (newMethodCall, "dbus_message_new_method_call") && load (appendArgs, "dbus_message_append_args")
               && load (sendWithReplyAndBlock, "dbus_connection_send_with_reply_and_block")
               && load (messageUnref, "dbus_message_unref")))
            return false;

        constexpr int systemBus = 1; // DBUS_BUS_SYSTEM
        connection = busGetPrivate (systemBus, nullptr);

        if (connection == nullptr)
            return false;

        setExitOnDisconnect (connection, 0); // libdbus beendet sonst das Programm, wenn der Bus wegfällt
        return true;
    }

    /// Ruft eine rtkit-Methode auf; true, wenn rtkit zustimmt.
    template <typename... Arguments>
    bool call (const char* method, Arguments... arguments)
    {
        auto* message = newMethodCall ("org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1",
                                       "org.freedesktop.RealtimeKit1", method);

        if (message == nullptr)
            return false;

        Message* reply = nullptr;

        if (appendArgs (message, arguments..., 0) != 0)
            reply = sendWithReplyAndBlock (connection, message, 2000, nullptr); // Fehlerantwort → nullptr

        messageUnref (message);

        if (reply == nullptr)
            return false;

        messageUnref (reply);
        return true;
    }
};

/// rtkit lehnt ab, solange der Prozess die Rechenzeit seiner Echtzeit-Threads nicht begrenzt.
bool limitRealtimeRunTime()
{
    rlimit limit {};

    if (getrlimit (RLIMIT_RTTIME, &limit) != 0)
        return false;

    if (limit.rlim_max != RLIM_INFINITY && limit.rlim_max <= rtkitMaxRealtimeMicros)
        return true; // schon gesetzt (etwa von PipeWire)

    limit.rlim_cur = rtkitMaxRealtimeMicros;
    limit.rlim_max = rtkitMaxRealtimeMicros;
    return setrlimit (RLIMIT_RTTIME, &limit) == 0;
}

/// Kernel-Nummer eines fremden Threads. glibc kennt dafür keine Funktion; die Nummer steckt aber in
/// der Kennung seiner CPU-Uhr (Kernel-ABI: Uhr = (~tid << 3) | 6).
pid_t kernelThreadId (pthread_t thread)
{
    clockid_t clock {};

    if (pthread_getcpuclockid (thread, &clock) != 0)
        return -1;

    const auto threadId = static_cast<pid_t> (~(clock >> 3));
    timespec probe {};

    // Gegenprobe: Zu dieser Nummer muss es in diesem Prozess einen Thread mit laufender Uhr geben.
    return threadId > 0 && clock_gettime (clock, &probe) == 0 ? threadId : -1;
}

/// Fragt rtkit für einen Thread; true, wenn er jetzt Echtzeit hat. Nur vom Antrags-Thread aufgerufen.
bool askRtkit (DBus& bus, pid_t threadId)
{
    constexpr int uint64Type = 't';
    constexpr int uint32Type = 'u';
    auto process = static_cast<std::uint64_t> (getpid());
    auto thread = static_cast<std::uint64_t> (threadId);
    auto priority = rtkitPriority;

    return bus.call ("MakeThreadRealtimeWithPID", uint64Type, &process, uint64Type, &thread, uint32Type, &priority);
}

bool threadExists (pid_t threadId)
{
    char path[64];
    std::snprintf (path, sizeof (path), "/proc/self/task/%d", static_cast<int> (threadId));
    return access (path, F_OK) == 0;
}

/// Anträge laufen über einen eigenen Thread, nicht sofort, aus zwei Gründen:
/// 1. Beim Laden eines Projekts legt Tracktion seine Helfer mehrmals neu an. rtkit erlaubt aber nur
///    rund 20 Anträge in 20 Sekunden je Nutzer; sofortige Anträge für kurzlebige Helfer würden das
///    Kontingent verbrauchen, bevor die endgültigen an der Reihe sind. Darum wartet jeder Antrag
///    kurz und entfällt, wenn es den Thread dann nicht mehr gibt.
/// 2. Lehnt rtkit wegen des Kontingents ab, wird der Antrag später wiederholt.
struct Requests
{
    struct Pending
    {
        pid_t threadId = 0;
        std::chrono::steady_clock::time_point notBefore;
        int attempts = 0;
    };

    void add (pid_t threadId)
    {
        const std::lock_guard lock (mutex);
        pending.push_back ({ threadId, std::chrono::steady_clock::now() + firstDelay, 0 });

        if (! running)
        {
            running = true;
            std::thread ([this] { run(); }).detach();
        }
    }

private:
    static constexpr auto firstDelay = std::chrono::milliseconds (500);
    static constexpr auto retryDelay = std::chrono::seconds (2);
    static constexpr int maxAttempts = 45; // anderthalb Minuten

    void run()
    {
        if (! tried)
        {
            tried = true;
            available = limitRealtimeRunTime() && bus.open();
        }

        for (;;)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (100));
            const std::lock_guard lock (mutex);
            const auto now = std::chrono::steady_clock::now();

            for (auto entry = pending.begin(); entry != pending.end();)
            {
                if (! threadExists (entry->threadId))
                {
                    entry = pending.erase (entry); // Helfer schon wieder weg
                    continue;
                }

                if (entry->notBefore > now)
                {
                    ++entry;
                    continue;
                }

                if (available && askRtkit (bus, entry->threadId))
                {
                    ++numGranted;
                    entry = pending.erase (entry);
                    continue;
                }

                if (! available || ++entry->attempts >= maxAttempts)
                {
                    ++numRefused;
                    entry = pending.erase (entry);
                    continue;
                }

                // Abgelehnt, meist wegen des Kontingents: alle fälligen Anträge später noch einmal,
                // statt rtkit mit weiteren Anfragen zu belegen.
                for (auto& other : pending)
                    if (other.notBefore <= now)
                        other.notBefore = now + retryDelay;

                break;
            }

            if (pending.empty())
            {
                running = false;
                return;
            }
        }
    }

    std::mutex mutex;
    std::vector<Pending> pending;
    DBus bus;
    bool running = false;
    bool tried = false;
    bool available = false;
};

Requests& requests()
{
    static auto* instance = new Requests(); // bewusst nie zerstört: der Antrags-Thread kann beim Beenden noch laufen
    return *instance;
}
} // namespace

extern "C"
{
/// Ersatz für pthread_setschedparam in tracktion_graph.cpp (siehe CMakeLists.txt): erst der normale
/// Weg, bei fehlender Berechtigung für eine Echtzeit-Klasse ein Antrag bei rtkit (kurz verzögert).
int fk_pthread_setschedparam (pthread_t thread, int policy, const sched_param* parameters) noexcept
{
    const int result = pthread_setschedparam (thread, policy, parameters);

    if (result != EPERM || (policy != SCHED_RR && policy != SCHED_FIFO))
        return result;

    if (const auto threadId = kernelThreadId (thread); threadId > 0)
    {
        requests().add (threadId); // rtkit antwortet später; der Thread läuft bis dahin normal weiter
        return 0;
    }

    ++numRefused;
    return result;
}

/// Für Diagnose und Tests: wie viele Threads Echtzeit über rtkit bekommen haben bzw. nicht.
int fk_realtime_threads_granted() noexcept { return numGranted.load(); }
int fk_realtime_threads_refused() noexcept { return numRefused.load(); }
}
