#pragma once

#include <cstddef>
#include <vector>

namespace fk::dsp::dynamics
{

/// Größter Wert der letzten N Eingaben, in gleichbleibend kurzer Zeit je Sample.
///
/// Statt bei jedem Sample das ganze Fenster zu durchsuchen, merkt sich die Klasse nur die
/// Kandidaten: Werte, die noch das Maximum werden können. Ein neuer Wert wirft alle kleineren
/// hinaus (sie sind älter und kleiner, können also nie mehr gewinnen); vorn steht immer das
/// Maximum, bis es aus dem Fenster fällt ("monotone Warteschlange").
///
/// Echtzeit: prepare() allokiert, push() nicht.
class SlidingMaximum final
{
public:
    void prepare (std::size_t windowLength);
    void reset() noexcept;

    /// Nimmt einen Wert auf und liefert das Maximum der letzten windowLength Werte.
    [[nodiscard]] float push (float value) noexcept;

private:
    struct Candidate
    {
        float value = 0.0f;
        std::size_t position = 0;
    };

    std::vector<Candidate> candidates; ///< Ringpuffer, vom Kopf an absteigend sortiert
    std::size_t head = 0;
    std::size_t count = 0;
    std::size_t position = 0;
};

} // namespace fk::dsp::dynamics
