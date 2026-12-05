#include "fk/dsp/dynamics/TransientShaper.h"

#include "fk/dsp/units/Decibels.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::dynamics
{

namespace
{
constexpr float maxGainDb = 15.0f;
constexpr float floorLevel = 1e-5f; ///< −100 dB: darunter gilt Stille, die Regelung ruht

float coefficient (double seconds, double sampleRate) noexcept
{
    return static_cast<float> (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
}
} // namespace

void TransientShaper::prepare (double sampleRate) noexcept
{
    attackFast = { 0.0f, coefficient (0.0003, sampleRate), coefficient (0.100, sampleRate) };
    attackSlow = { 0.0f, coefficient (0.020, sampleRate), 1.0f }; // fällt sofort mit: nur der Anstieg ist träge
    sustainSlow = { 0.0f, 1.0f, coefficient (0.600, sampleRate) };
    sustainFast = { 0.0f, 1.0f, coefficient (0.060, sampleRate) };
    gainSmoothing = coefficient (0.001, sampleRate);
    reset();
}

void TransientShaper::reset() noexcept
{
    attackFast.value = 0.0f;
    attackSlow.value = 0.0f;
    sustainSlow.value = 0.0f;
    sustainFast.value = 0.0f;
    smoothedGainDb = 0.0f;
}

void TransientShaper::setAttack (float amount) noexcept
{
    attackAmount = std::clamp (amount, -1.0f, 1.0f);
}

void TransientShaper::setSustain (float amount) noexcept
{
    sustainAmount = std::clamp (amount, -1.0f, 1.0f);
}

void TransientShaper::setOutputDb (float outputDb) noexcept
{
    outputLinear = units::decibelsToGain (outputDb);
}

void TransientShaper::process (std::span<float> left, std::span<float> right) noexcept
{
    const std::size_t count = std::min (left.size(), right.size());

    for (std::size_t n = 0; n < count; ++n)
    {
        const float level = std::max (std::abs (left[n]), std::abs (right[n]));
        const float fast = attackFast.process (level);
        // Die träge Hüllkurve folgt der schnellen (nicht dem Signal): Im Ausklang sind beide gleich,
        // nur beim Einschwingen hinkt sie hinterher.
        const float slow = attackSlow.process (fast);
        const float tail = sustainSlow.process (level);
        const float body = sustainFast.process (level);

        float wantedDb = 0.0f;

        if (tail > floorLevel)
        {
            // Abstände in dB: unabhängig davon, wie laut das Signal insgesamt ist.
            const float attackDb = 20.0f * std::log10 (std::max (fast, floorLevel) / std::max (slow, floorLevel));
            const float sustainDb = 20.0f * std::log10 (std::max (tail, floorLevel) / std::max (body, floorLevel));
            wantedDb =
                std::clamp (attackAmount * std::max (0.0f, attackDb) + sustainAmount * std::max (0.0f, sustainDb),
                            -maxGainDb,
                            maxGainDb);
        }

        // Nach unten sofort: Kommt ein neuer Schlag, während der Ausklang des vorigen noch angehoben
        // ist, darf die Anhebung nicht auf den Anschlag durchschlagen. Nach oben über 1 ms geglättet.
        smoothedGainDb =
            wantedDb < smoothedGainDb ? wantedDb : smoothedGainDb + gainSmoothing * (wantedDb - smoothedGainDb);
        const float gain = units::decibelsToGain (smoothedGainDb) * outputLinear;
        left[n] *= gain;
        right[n] *= gain;
    }
}

float TransientShaper::getCurrentGainDb() const noexcept
{
    return smoothedGainDb;
}

} // namespace fk::dsp::dynamics
