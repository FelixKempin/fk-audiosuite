#pragma once

#include <cmath>
#include <numbers>

namespace fk::dsp::modulation
{

/// Langsame Schwingung zum Modulieren (Chorus, Phaser, Tremolo, Filter). Ein Phasenzähler von
/// 0 bis 1; die Form wird beim Lesen gewählt, mit beliebigem Phasenversatz. So liefern linker und
/// rechter Kanal oder mehrere Stimmen versetzte Werte derselben Schwingung.
/// Echtzeit: allokiert nie. Ein sin() je Lesen; für Modulation reicht das (kein Audiosignal).
class Lfo final
{
public:
    enum class Shape
    {
        sine,
        triangle,
        square
    };

    void prepare (double newSampleRate) noexcept { sampleRate = newSampleRate; }
    void reset() noexcept { phase = 0.0; }
    void setRateHz (double rateHz) noexcept { increment = rateHz / sampleRate; }

    /// Wert von −1 bis +1 zur aktuellen Phase plus offset (in Perioden, 0,25 = 90°).
    [[nodiscard]] float read (Shape shape, double offset = 0.0) const noexcept
    {
        double position = phase + offset;
        position -= std::floor (position);

        switch (shape)
        {
            case Shape::triangle:
                return static_cast<float> (position < 0.5 ? 4.0 * position - 1.0 : 3.0 - 4.0 * position);
            case Shape::square:
                return position < 0.5 ? 1.0f : -1.0f;
            case Shape::sine:
                break;
        }

        return static_cast<float> (std::sin (2.0 * std::numbers::pi * position));
    }

    /// Rückt um ein Sample weiter.
    void advance() noexcept
    {
        phase += increment;

        if (phase >= 1.0)
            phase -= 1.0;
    }

private:
    double sampleRate = 48000.0;
    double phase = 0.0;
    double increment = 0.0;
};

} // namespace fk::dsp::modulation
