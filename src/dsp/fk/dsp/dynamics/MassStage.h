#pragma once

#include "fk/dsp/filters/Biquad.h"

#include <array>
#include <atomic>
#include <span>

namespace fk::dsp::dynamics
{

/// MASS: ein Regler, der den Klang dichter macht (zuerst in FK Wave, dort hinter der Endstufe; als Plugin FK Mass).
/// Kennt weder JUCE noch Oberfläche.
///
/// Drei Bänder (Trennung bei 140 Hz und 2,2 kHz, Linkwitz-Riley vierter Ordnung, in der Summe ein Allpass).
/// Je Band, für beide Kanäle gemeinsam:
/// - Aufwärtskompression gegen die eigene Spitze: Ein schneller Spitzenwert (Pegel jetzt) wird mit einem
///   langsamen (Pegel der letzten Sekunde) verglichen. Liegt der Pegel darunter, wird das Band angehoben,
///   um 0,6 dB je dB Abstand, bis 30 dB Abstand; weiter darunter (Ausklang ins Nichts, Stille) fällt die
///   Anhebung wieder auf null. Ausklang, leise Obertöne und die Täler einer Schwebung kommen nach vorn,
///   die Spitze des Bandes bleibt, wo sie war.
/// - Angleichen der Bänder: Ein Band, das mehr als 6 dB unter dem lautesten liegt, wird zu 70 % dorthin
///   gezogen. Bässe und Höhen stehen dichter am Mittenband.
/// Dazu: das Bassband wird zur Mitte hin schmal (bei vollem Regler mono), und die Summe läuft durch eine
/// weiche Kennlinie, die auf die laufende Spitze bezogen ist (rundet Spitzen, unabhängig vom Pegel).
///
/// Alles ist auf den Pegel des Programms bezogen, nicht auf feste Schwellen: Der Regler wirkt bei einem
/// leisen und einem lauten Preset gleich. Regler 0: process() rührt das Signal nicht an (bitgleich).
///
/// Threads: prepare() bei stehendem Audio; setAmount(), process(), reset() im Audio-Thread, ohne Allokation.
class MassStage final
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    /// 0…1
    void setAmount (float amount) noexcept;
    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Größte Anhebung eines Bandes im letzten Aufruf von process(), in dB (für die Anzeige).
    [[nodiscard]] float getBoostDb() const noexcept;

private:
    static constexpr int bands = 3;
    using Filter = filters::Biquad<double>;

    /// Linkwitz-Riley vierter Ordnung: zwei gleiche Butterworth-Filter hintereinander.
    struct Pair
    {
        Filter first, second;
        [[nodiscard]] double process (double input) noexcept
        {
            return second.processSample (first.processSample (input));
        }
        void set (const Filter::Coefficients& coefficients) noexcept
        {
            first.setCoefficients (coefficients);
            second.setCoefficients (coefficients);
        }
        void reset() noexcept
        {
            first.reset();
            second.reset();
        }
    };

    struct Channel
    {
        Pair lowSplit, highSplit;   ///< Trennung bei 140 Hz: Tiefpass, Hochpass
        Pair midSplit, topSplit;    ///< Trennung bei 2,2 kHz im oberen Zweig
        Pair lowAllLow, lowAllHigh; ///< dieselbe Trennung im Bassband, wieder summiert: gleicht die Phase an
    };

    void split (Channel& channel, double input, std::array<double, bands>& out) noexcept;

    double sampleRate = 48000.0;
    std::array<Channel, 2> channels;
    std::array<double, bands> fast {}; ///< schneller Spitzenwert je Band
    std::array<double, bands> slow {}; ///< langsamer Spitzenwert je Band
    std::array<double, bands> gain { 1.0, 1.0, 1.0 };
    std::array<double, bands> fastDecay {};
    double slowDecay = 0.0;
    double gainRise = 0.0;
    double gainFall = 0.0;
    double sumPeak = 0.0; ///< langsamer Spitzenwert der Summe (Bezug der weichen Kennlinie)
    float target = 0.0f;
    double amount = 0.0; ///< geglättet
    double amountStep = 0.0;
    bool idle = true;
    std::atomic<float> boost { 0.0f };
};

} // namespace fk::dsp::dynamics
