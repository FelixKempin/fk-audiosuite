#pragma once

#include <span>

namespace fk::dsp::nonlinear
{

/// Clipper: schneidet Spitzen oberhalb einer Grenze ab, ohne Zeitverhalten.
///
/// Anders als ein Limiter regelt er nichts nach: Jeder Wert wird für sich durch die Kennlinie
/// geschickt. Das hält kurze Spitzen (Snare, Kick) unhörbar kurz in Schach und macht eine Spur
/// lauter, erzeugt aber Obertöne, sobald er lange greift.
///
/// Kennlinie: bis zum Knie gerade, darüber läuft sie mit tanh weich gegen die Grenze. Softness 0
/// legt das Knie auf die Grenze (hartes Abschneiden), Softness 1 beginnt bei null (reine tanh-Kurve).
/// Am Knie ist die Steigung stetig.
///
/// Aliasing: Das Plugin legt einen HalfbandOversampler darum. Echtzeit: allokiert nie.
class Clipper final
{
public:
    void setCeilingDb (float ceilingDb) noexcept;

    /// 0 (hart) bis 1 (weich).
    void setSoftness (float softness) noexcept;

    [[nodiscard]] float processSample (float input) const noexcept;
    void process (std::span<float> buffer) const noexcept;

private:
    float ceiling = 1.0f;
    float knee = 1.0f; ///< Anteil der Grenze, bis zu dem die Kennlinie gerade ist
};

} // namespace fk::dsp::nonlinear
