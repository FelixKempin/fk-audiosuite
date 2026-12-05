#pragma once

#include <array>
#include <cstddef>
#include <span>

namespace fk::dsp::analysis
{

/// Misst den wahren Spitzenwert (True Peak) eines Kanals.
///
/// Die Abtastwerte sind nur Stützstellen: Zwischen zwei Samples kann die Welle höher liegen als
/// beide (ein Sinus bei einem Viertel der Abtastrate, um 45° versetzt abgetastet, zeigt 0,71
/// und ist in Wahrheit 1,0). Der Wandler gibt diese Welle aus und kann dabei übersteuern, obwohl
/// kein Sample die Grenze erreicht. Abhilfe nach ITU-R BS.1770: das Signal vierfach interpolieren
/// (FIR-Tiefpass mit 48 Koeffizienten, als vier Teilfilter zu je zwölf) und den größten Betrag der
/// Zwischenwerte nehmen.
///
/// Der Wert zu einem Eingangssample erscheint um getLatencySamples() verzögert (Laufzeit des
/// Filters); ein Limiter rechnet das in seine Vorausschau ein.
///
/// Echtzeit: allokiert nie.
class TruePeakMeter final
{
public:
    TruePeakMeter() noexcept;

    void reset() noexcept;

    /// Größter Betrag der vier Zwischenwerte zu diesem Sample (linear).
    [[nodiscard]] float processSample (float input) noexcept;

    /// Größter wahrer Spitzenwert im Puffer (linear).
    [[nodiscard]] float process (std::span<const float> buffer) noexcept;

    [[nodiscard]] static constexpr std::size_t getLatencySamples() noexcept { return tapsPerPhase / 2; }

private:
    static constexpr std::size_t phases = 4;
    static constexpr std::size_t tapsPerPhase = 12;

    std::array<std::array<float, tapsPerPhase>, phases> coefficients {};
    std::array<float, tapsPerPhase> history {};
    std::size_t writeIndex = 0;
};

} // namespace fk::dsp::analysis
