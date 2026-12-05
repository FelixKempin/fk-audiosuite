#pragma once

#include <span>

namespace fk::dsp::dynamics
{

/// Transient Shaper: macht den Anschlag eines Klangs lauter oder leiser und, getrennt davon,
/// seinen Ausklang. Ohne Threshold: wirkt bei leisen und lauten Schlägen gleich.
///
/// Prinzip: Zwei Hüllkurven desselben Signals werden verglichen.
/// - Anschlag: eine Hüllkurve steigt sofort, die andere folgt ihr nach oben träge (20 ms), nach
///   unten sofort. Solange die schnelle über der trägen liegt, ist gerade ein Einschwinger: Der
///   Abstand in dB mal Attack ist die Anhebung. Im Ausklang sind beide gleich.
/// - Ausklang: eine Hüllkurve fällt langsam (600 ms), die andere schnell (60 ms). Solange die
///   langsame über der schnellen liegt, klingt etwas aus: Der Abstand mal Sustain ist die Anhebung.
/// Attack > 0 macht Drums knackiger, < 0 weicher; Sustain > 0 holt Raum und Ausklang hoch,
/// < 0 macht trockener und kürzer.
///
/// Echtzeit: allokiert nie.
class TransientShaper final
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void setAttack (float amount) noexcept;  ///< −1 bis +1
    void setSustain (float amount) noexcept; ///< −1 bis +1
    void setOutputDb (float outputDb) noexcept;

    void process (std::span<float> left, std::span<float> right) noexcept;

    /// Aktuelle Verstärkung durch die Regelung in dB (positiv = Anhebung).
    [[nodiscard]] float getCurrentGainDb() const noexcept;

private:
    /// Hüllkurve mit eigenem Anstieg und Abfall.
    struct Follower
    {
        float value = 0.0f;
        float rise = 1.0f;
        float fall = 1.0f;
        [[nodiscard]] float process (float input) noexcept
        {
            value += (input > value ? rise : fall) * (input - value);
            return value;
        }
    };

    Follower attackFast;
    Follower attackSlow;
    Follower sustainSlow;
    Follower sustainFast;
    float attackAmount = 0.0f;
    float sustainAmount = 0.0f;
    float outputLinear = 1.0f;
    float smoothedGainDb = 0.0f;
    float gainSmoothing = 1.0f;
};

} // namespace fk::dsp::dynamics
