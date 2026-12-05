#include "fk/dsp/nonlinear/TubeStage.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace fk::dsp::nonlinear
{

namespace
{
constexpr std::size_t tableSize = 2048;
constexpr double tableMin = -1.6; ///< normierte Gitterspannung am Tabellenanfang (tief in der Sperrung)
constexpr double tableMax = 1.6;
constexpr float gridSwing = 0.25f * 0.45f; ///< Gitterhub bei Eingang 1 und Drive 0 dB
constexpr double gridConductionSharpness = 14.0;
constexpr double chargeMs = 2.0;
constexpr double recoverMs = 120.0;
constexpr float maxShift = 0.35f;

/// Weiche Begrenzung der Gitterspannung nach oben: Über 0 zieht das Gitter Strom, und der
/// Quellwiderstand lässt die Spannung kaum weiter steigen.
double limitGrid (double gridVoltage) noexcept
{
    const double x = gridConductionSharpness * gridVoltage;

    if (x > 30.0)
        return 0.0;

    return gridVoltage - std::log1p (std::exp (x)) / gridConductionSharpness;
}

/// Anodenstrom (normiert, 0 bis 1) zur Gitterspannung: Lösung von i = (g + 1 − i)^1,5.
/// Die linke Seite wächst mit i, die rechte fällt: genau eine Lösung, per Bisektion.
double solvePlateCurrent (double gridVoltage) noexcept
{
    const double grid = limitGrid (gridVoltage);
    double low = 0.0;
    double high = 1.0;

    for (int step = 0; step < 48; ++step)
    {
        const double middle = 0.5 * (low + high);
        const double drive = std::max (0.0, grid + 1.0 - middle);

        if (middle < std::pow (drive, 1.5))
            low = middle;
        else
            high = middle;
    }

    return 0.5 * (low + high);
}

const std::array<float, tableSize>& currentTable() noexcept
{
    static const std::array<float, tableSize> table = []
    {
        std::array<float, tableSize> values {};

        for (std::size_t i = 0; i < tableSize; ++i)
        {
            const double grid = tableMin + (tableMax - tableMin) * static_cast<double> (i) / (tableSize - 1);
            values[i] = static_cast<float> (solvePlateCurrent (grid));
        }

        return values;
    }();

    return table;
}
} // namespace

float TubeStage::plateCurrent (float gridVoltage) noexcept
{
    const auto& table = currentTable();
    const float position =
        std::clamp (
            (gridVoltage - static_cast<float> (tableMin)) / static_cast<float> (tableMax - tableMin), 0.0f, 1.0f) *
        static_cast<float> (tableSize - 1);
    const std::size_t index = std::min (static_cast<std::size_t> (position), tableSize - 2);
    const float fraction = position - static_cast<float> (index);
    return table[index] + fraction * (table[index + 1] - table[index]);
}

void TubeStage::prepare (double sampleRate) noexcept
{
    dcBlocker.prepare (sampleRate, filters::OnePole::Mode::highPass, 10.0);
    chargeCoefficient = static_cast<float> (1.0 - std::exp (-1.0 / (chargeMs * 0.001 * sampleRate)));
    recoverCoefficient = static_cast<float> (1.0 - std::exp (-1.0 / (recoverMs * 0.001 * sampleRate)));
    updateOperatingPoint();
    reset();
}

void TubeStage::reset() noexcept
{
    dcBlocker.reset();
    gridShift = 0.0f;
}

void TubeStage::setDriveDb (float driveDb) noexcept
{
    driveLinear = std::pow (10.0f, driveDb / 20.0f);
}

void TubeStage::setBias (float newBias) noexcept
{
    bias = std::clamp (newBias, -1.0f, 1.0f);
    updateOperatingPoint();
}

void TubeStage::updateOperatingPoint() noexcept
{
    restGrid = -0.45f + 0.25f * bias;
    restCurrent = plateCurrent (restGrid);

    // Steigung der Kennlinie im Arbeitspunkt, damit kleine Signale mit Verstärkung 1 durchgehen.
    constexpr float step = 0.01f;
    const float slope = (plateCurrent (restGrid + step) - plateCurrent (restGrid - step)) / (2.0f * step);
    slopeScale = 1.0f / (slope * gridSwing);
}

float TubeStage::shape (float input) const noexcept
{
    const float grid = restGrid + input * driveLinear * gridSwing;
    return (plateCurrent (grid) - restCurrent) * slopeScale;
}

float TubeStage::processSample (float input) noexcept
{
    const float grid = restGrid + input * driveLinear * gridSwing - gridShift;

    // Gitterstrom fließt, soweit das Gitter über 0 will: Er lädt den Koppelkondensator schnell,
    // der sich über den Gitterableitwiderstand langsam wieder entlädt.
    const float excess = std::min (std::max (0.0f, grid), maxShift);
    const float coefficient = excess > gridShift ? chargeCoefficient : recoverCoefficient;
    gridShift += coefficient * (excess - gridShift);

    return dcBlocker.processSample ((plateCurrent (grid) - restCurrent) * slopeScale);
}

void TubeStage::process (std::span<float> buffer) noexcept
{
    for (float& sample : buffer)
        sample = processSample (sample);
}

} // namespace fk::dsp::nonlinear
