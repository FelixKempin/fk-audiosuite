#include "fk/dsp/dynamics/MassStage.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::dynamics
{

namespace
{
constexpr double lowCrossHz = 140.0;
constexpr double highCrossHz = 2200.0;
constexpr double butterworthQ = std::numbers::sqrt2 / 2.0;
constexpr std::array<double, 3> fastSeconds { 0.120, 0.060, 0.040 }; // Bass braucht länger als eine Periode
constexpr double slowSeconds = 1.2;
constexpr double gainRiseSeconds = 0.050;
constexpr double gainFallSeconds = 0.0005;
constexpr double amountSeconds = 0.020;
constexpr double ratio = 0.6;        // dB Anhebung je dB Abstand zur eigenen Spitze
constexpr double fullRangeDb = 30.0; // bis hierhin wächst die Anhebung
constexpr double gateRangeDb = 48.0; // ab hier ist sie wieder null
constexpr double levelGapDb = 6.0;   // so weit darf ein Band unter dem lautesten liegen
constexpr double levelPull = 0.7;
constexpr double floorLevel = 1e-7;   // −140 dB: darunter gilt Stille
constexpr double fadeInAmount = 0.05; // bis hierhin blendet der Regler von trocken auf bearbeitet
constexpr double shapeDrive = 1.6;

double decayFor (double seconds, double sampleRate) noexcept
{
    return std::exp (-1.0 / (seconds * sampleRate));
}

double toDb (double level) noexcept
{
    return 20.0 * std::log10 (std::max (level, floorLevel));
}
} // namespace

void MassStage::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    using filters::FilterType;
    const auto low = Filter::makeCoefficients (FilterType::lowPass, sampleRate, lowCrossHz, butterworthQ);
    const auto high = Filter::makeCoefficients (FilterType::highPass, sampleRate, lowCrossHz, butterworthQ);
    const auto mid = Filter::makeCoefficients (FilterType::lowPass, sampleRate, highCrossHz, butterworthQ);
    const auto top = Filter::makeCoefficients (FilterType::highPass, sampleRate, highCrossHz, butterworthQ);

    for (auto& channel : channels)
    {
        channel.lowSplit.set (low);
        channel.highSplit.set (high);
        channel.midSplit.set (mid);
        channel.topSplit.set (top);
        channel.lowAllLow.set (mid);
        channel.lowAllHigh.set (top);
    }

    for (std::size_t band = 0; band < fastDecay.size(); ++band)
        fastDecay[band] = decayFor (fastSeconds[band], sampleRate);

    slowDecay = decayFor (slowSeconds, sampleRate);
    gainRise = 1.0 - decayFor (gainRiseSeconds, sampleRate);
    gainFall = 1.0 - decayFor (gainFallSeconds, sampleRate);
    amountStep = 1.0 / (amountSeconds * sampleRate);
    amount = static_cast<double> (target);
    reset();
}

void MassStage::reset() noexcept
{
    for (auto& channel : channels)
        for (auto* pair : { &channel.lowSplit,
                            &channel.highSplit,
                            &channel.midSplit,
                            &channel.topSplit,
                            &channel.lowAllLow,
                            &channel.lowAllHigh })
            pair->reset();

    fast = {};
    slow = {};
    gain = { 1.0, 1.0, 1.0 };
    sumPeak = 0.0;
    idle = true;
    boost.store (0.0f);
}

void MassStage::setAmount (float newAmount) noexcept
{
    target = std::clamp (newAmount, 0.0f, 1.0f);
}

float MassStage::getBoostDb() const noexcept
{
    return boost.load();
}

void MassStage::split (Channel& channel, double input, std::array<double, bands>& out) noexcept
{
    const double low = channel.lowSplit.process (input);
    const double upper = channel.highSplit.process (input);
    // Das Bassband durchläuft dieselbe zweite Trennung und wird wieder summiert (Allpass): Dann stimmt seine
    // Phase mit Mitten und Höhen überein, und die drei Bänder ergeben zusammen einen Allpass.
    out[0] = channel.lowAllLow.process (low) + channel.lowAllHigh.process (low);
    out[1] = channel.midSplit.process (upper);
    out[2] = channel.topSplit.process (upper);
}

void MassStage::process (std::span<float> left, std::span<float> right) noexcept
{
    const double wanted = static_cast<double> (target);

    // Regler zu und ausgeblendet: nichts rechnen, nichts ändern.
    if (wanted <= 0.0 && amount <= 0.0)
    {
        if (! idle)
            reset();

        return;
    }

    idle = false;
    double largestBoost = 1.0;
    const std::size_t count = std::min (left.size(), right.size());

    for (std::size_t i = 0; i < count; ++i)
    {
        amount += std::clamp (wanted - amount, -amountStep, amountStep);

        const double dryLeft = static_cast<double> (left[i]);
        const double dryRight = static_cast<double> (right[i]);
        std::array<double, bands> bandLeft {};
        std::array<double, bands> bandRight {};
        split (channels[0], dryLeft, bandLeft);
        split (channels[1], dryRight, bandRight);

        // Spitzenwerte je Band, beide Kanäle gemeinsam (das Stereobild bleibt stehen).
        double loudest = 0.0;

        for (std::size_t band = 0; band < bands; ++band)
        {
            const double level = std::max (std::abs (bandLeft[band]), std::abs (bandRight[band]));
            fast[band] = std::max (level, fast[band] * fastDecay[band]);
            slow[band] = std::max (fast[band], slow[band] * slowDecay);
            loudest = std::max (loudest, slow[band]);
        }

        const double loudestDb = toDb (loudest);
        double wetLeft = 0.0;
        double wetRight = 0.0;

        for (std::size_t band = 0; band < bands; ++band)
        {
            // Bezug: die eigene Spitze, zum lautesten Band hingezogen, wenn es weit darunter liegt.
            double referenceDb = toDb (slow[band]);
            referenceDb += levelPull * std::max (0.0, loudestDb - levelGapDb - referenceDb);
            const double distance = std::max (0.0, referenceDb - toDb (fast[band]));
            const double effective =
                distance <= fullRangeDb
                    ? distance
                    : std::max (0.0, fullRangeDb * (gateRangeDb - distance) / (gateRangeDb - fullRangeDb));
            const double wantedGain =
                slow[band] > floorLevel ? std::pow (10.0, amount * ratio * effective / 20.0) : 1.0;
            gain[band] += (wantedGain < gain[band] ? gainFall : gainRise) * (wantedGain - gain[band]);
            largestBoost = std::max (largestBoost, gain[band]);

            double bandL = bandLeft[band];
            double bandR = bandRight[band];

            if (band == 0)
            {
                // Bass zur Mitte: bei vollem Regler mono.
                const double centre = 0.5 * (bandL + bandR);
                bandL = centre + (1.0 - amount) * (bandL - centre);
                bandR = centre + (1.0 - amount) * (bandR - centre);
            }

            wetLeft += bandL * gain[band];
            wetRight += bandR * gain[band];
        }

        // Weiche Kennlinie, bezogen auf die laufende Spitze der Summe: rundet, was über die Spitze hinausragt.
        sumPeak = std::max ({ std::abs (wetLeft), std::abs (wetRight), sumPeak * slowDecay });

        if (sumPeak > floorLevel)
        {
            static const double normalise = 1.0 / std::tanh (shapeDrive);
            const double shape = 0.5 * amount;
            const auto shaped = [this, shape] (double value)
            { return value + shape * (sumPeak * std::tanh (shapeDrive * value / sumPeak) * normalise - value); };
            wetLeft = shaped (wetLeft);
            wetRight = shaped (wetRight);
        }

        // Unten am Regler von trocken auf bearbeitet blenden (die Trennung dreht die Phase).
        const double blend = std::min (1.0, amount / fadeInAmount);
        left[i] = static_cast<float> (dryLeft + blend * (wetLeft - dryLeft));
        right[i] = static_cast<float> (dryRight + blend * (wetRight - dryRight));
    }

    boost.store (static_cast<float> (20.0 * std::log10 (largestBoost)));
}

} // namespace fk::dsp::dynamics
