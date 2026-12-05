#pragma once

#include "fk/dsp/filters/OnePole.h"

#include <span>

namespace fk::dsp::nonlinear
{

/// Eine Triodenstufe (Kathodenschaltung) als Klangfärber für Kompressor, Delay und Sättigung.
/// Bewusst schlank: eine Kennlinie aus der Röhrenphysik plus das eine dynamische Verhalten, das
/// man hört. Kein Schaltungslöser.
///
/// Kennlinie: Der Anodenstrom folgt dem Raumladungsgesetz I = K · (Ug + Ua/µ)^1,5, und die
/// Anodenspannung sinkt mit dem Strom am Anodenwiderstand (Ua = Ub − Ra · I). Beides zusammen
/// ergibt eine Kurve, die zur einen Seite weich ausläuft (die Röhre sperrt) und zur anderen
/// hart begrenzt (das Gitter wird positiv und zieht Strom). Die Krümmung in der Mitte macht den
/// zweiten Oberton, der als "warm" gilt. Die Kurve wird einmal als Tabelle berechnet.
///
/// Dynamik: Gitterstrom lädt den Koppelkondensator. Bei starker Übersteuerung wandert der
/// Arbeitspunkt deshalb Richtung Sperrung und erholt sich danach langsam: laute Stellen werden
/// unsymmetrischer und etwas leiser, der Klang "atmet".
///
/// Pegel: Bei kleinem Signal ist die Verstärkung 1 mal Drive (in Phase). Den Ausgleich des
/// Ausgangspegels macht das Plugin. Ein Hochpass bei 10 Hz nimmt den Gleichanteil heraus.
///
/// Aliasing: Die Kennlinie erzeugt Obertöne; das Plugin legt einen HalfbandOversampler darum.
/// Echtzeit: prepare() rechnet beim ersten Aufruf die Tabelle; processSample() allokiert nicht.
class TubeStage final
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /// Pegel am Gitter. 0 dB: Vollaussteuerung (±1) nutzt ein Viertel des Gitterhubs, leichte Färbung.
    void setDriveDb (float driveDb) noexcept;

    /// Arbeitspunkt, −1 bis +1. 0 liegt mittig; positiv rückt ihn an den Gitterstrom (härter),
    /// negativ an die Sperrung (weicher, mehr zweiter Oberton).
    void setBias (float bias) noexcept;

    [[nodiscard]] float processSample (float input) noexcept;
    void process (std::span<float> buffer) noexcept;

    /// Die statische Kennlinie für Anzeigen und Tests: Ausgang zu einem Gleichwert am Eingang,
    /// mit dem eingestellten Drive und Arbeitspunkt, ohne Dynamik und Hochpass.
    [[nodiscard]] float shape (float input) const noexcept;

private:
    [[nodiscard]] static float plateCurrent (float gridVoltage) noexcept;
    void updateOperatingPoint() noexcept;

    filters::OnePole dcBlocker;
    float driveLinear = 1.0f;
    float bias = 0.0f;
    float restGrid = -0.45f;  ///< Gitterspannung in Ruhe (normiert: −1 sperrt, 0 Gitterstrom)
    float restCurrent = 0.0f; ///< Anodenstrom in Ruhe
    float slopeScale = 1.0f;  ///< bringt die Kleinsignalverstärkung auf 1
    float gridShift = 0.0f;   ///< Verschiebung des Arbeitspunkts durch Gitterstrom
    float chargeCoefficient = 0.0f;
    float recoverCoefficient = 0.0f;
};

} // namespace fk::dsp::nonlinear
