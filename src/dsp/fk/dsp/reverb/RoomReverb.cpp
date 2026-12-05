#include "fk/dsp/reverb/RoomReverb.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::reverb
{

namespace
{
/// Was ein Raumprofil festlegt. Zeiten in Millisekunden bei size = 1.
struct ProfileData
{
    double minLineMs; ///< kürzeste und längste Leitung des Nachhalls
    double maxLineMs;
    double earlyStartMs; ///< erste und letzte frühe Reflexion
    double earlyEndMs;
    std::size_t earlyTaps; ///< 0 = keine (Platte)
    float earlyLevel;      ///< Pegel der frühen Reflexionen gegenüber dem Nachhall
    float diffusionScale;  ///< Faktor auf die eingestellte Diffusion
    float modulationScale; ///< Faktor auf die eingestellte Modulation
    double diffuserScale;  ///< Faktor auf die Allpasslängen
    unsigned int seed;     ///< Startwert für die Streuung der frühen Reflexionen
};

constexpr std::array<ProfileData, 6> profiles { {
    { 12.0, 43.0, 3.0, 28.0, 10, 1.0f, 0.85f, 0.6f, 0.7, 11u },   // room
    { 18.0, 61.0, 5.0, 45.0, 12, 0.9f, 1.0f, 0.7f, 1.0, 23u },    // chamber
    { 27.0, 89.0, 9.0, 80.0, 14, 0.8f, 1.0f, 1.0f, 1.3, 37u },    // hall
    { 41.0, 127.0, 18.0, 140.0, 16, 0.6f, 1.0f, 1.2f, 1.8, 53u }, // cathedral
    { 7.0, 37.0, 0.0, 0.0, 0, 0.0f, 1.15f, 1.4f, 0.5, 71u },      // plate
    { 5.0, 23.0, 1.0, 18.0, 12, 1.3f, 0.75f, 0.3f, 0.4, 89u },    // ambience
} };

constexpr float maxSize = 1.5f;
constexpr double maxPreDelayMs = 250.0;
constexpr double maxLineMs = 127.0;
constexpr double maxEarlyMs = 140.0;
constexpr double maxModulationMs = 0.8;
constexpr double bassSplitHz = 250.0;
constexpr std::array<double, 4> diffuserMsLeft { 4.77, 3.59, 12.73, 9.31 };
constexpr std::array<double, 4> diffuserMsRight { 5.03, 3.89, 11.87, 8.69 };
constexpr double maxDiffuserScale = 1.8;
constexpr std::array<double, 4> modulationRatesHz { 0.31, 0.43, 0.53, 0.67 };
constexpr std::array<std::size_t, 4> modulatedLines { 3, 7, 11, 15 };

// Vorzeichen der beiden Ausgangssummen: zwei Zeilen der Hadamard-Matrix, also orthogonal
// zueinander. Links und rechts sind dadurch dekorreliert (breit).
constexpr std::array<float, RoomReverb::numLines> leftSigns { 1, -1, 1, -1, 1, -1, 1, -1, 1, -1, 1, -1, 1, -1, 1, -1 };
constexpr std::array<float, RoomReverb::numLines> rightSigns { 1, 1, -1, -1, 1, 1, -1, -1, 1, 1, -1, -1, 1, 1, -1, -1 };

const ProfileData& dataFor (RoomReverb::Profile profile) noexcept
{
    return profiles[std::min (static_cast<std::size_t> (profile), profiles.size() - 1)];
}

bool isPrime (std::size_t value) noexcept
{
    if (value < 4)
        return value > 1;

    if (value % 2 == 0)
        return false;

    for (std::size_t divisor = 3; divisor * divisor <= value; divisor += 2)
        if (value % divisor == 0)
            return false;

    return true;
}

std::size_t nextPrime (std::size_t value) noexcept
{
    while (! isPrime (value))
        ++value;

    return value;
}

/// Hadamard-Transformation an Ort und Stelle (16 Werte): jede Leitung in jede, verlustfrei.
void hadamard (std::array<float, RoomReverb::numLines>& values) noexcept
{
    for (std::size_t half = 1; half < values.size(); half *= 2)
        for (std::size_t start = 0; start < values.size(); start += 2 * half)
            for (std::size_t i = start; i < start + half; ++i)
            {
                const float a = values[i];
                const float b = values[i + half];
                values[i] = a + b;
                values[i + half] = a - b;
            }

    for (float& value : values)
        value *= 0.25f; // 1/√16
}
} // namespace

void RoomReverb::Allpass::prepare (std::size_t maxSamples)
{
    buffer.assign (std::max<std::size_t> (1, maxSamples), 0.0f);
    length = buffer.size();
    index = 0;
}

void RoomReverb::Allpass::setLength (std::size_t samples) noexcept
{
    length = std::clamp<std::size_t> (samples, 1, buffer.size());
    index = index % length;
}

void RoomReverb::Allpass::reset() noexcept
{
    std::fill (buffer.begin(), buffer.end(), 0.0f);
    index = 0;
}

float RoomReverb::Allpass::processSample (float input, float gain) noexcept
{
    const float delayed = buffer[index];
    const float w = input + gain * delayed;
    buffer[index] = w;
    index = index + 1 >= length ? 0 : index + 1;
    return delayed - gain * w;
}

void RoomReverb::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    const auto samplesFor = [this] (double ms) { return static_cast<std::size_t> (ms * 0.001 * sampleRate) + 8; };

    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        preDelays[channel].prepare (samplesFor (maxPreDelayMs));
        earlyLines[channel].prepare (samplesFor (maxEarlyMs * static_cast<double> (maxSize)));
        lowCuts[channel].prepare (sampleRate, filters::OnePole::Mode::highPass, current.lowCutHz);
        highCuts[channel].prepare (sampleRate, filters::OnePole::Mode::lowPass, current.highCutHz);

        for (std::size_t i = 0; i < numDiffusers; ++i)
            diffusers[channel][i].prepare (
                samplesFor ((channel == 0 ? diffuserMsLeft[i] : diffuserMsRight[i]) * maxDiffuserScale));
    }

    for (std::size_t i = 0; i < numLines; ++i)
    {
        lines[i].prepare (samplesFor (maxLineMs * static_cast<double> (maxSize) + maxModulationMs) + 128);
        bassSplit[i].prepare (sampleRate, filters::OnePole::Mode::lowPass, bassSplitHz);
        damping[i].prepare (sampleRate, filters::OnePole::Mode::lowPass, current.dampingHz);
    }

    for (std::size_t i = 0; i < numModulated; ++i)
    {
        const double step = 2.0 * std::numbers::pi * modulationRatesHz[i] / sampleRate;
        lfos[i].cosStep = static_cast<float> (std::cos (step));
        lfos[i].sinStep = static_cast<float> (std::sin (step));
    }

    duckAttack = static_cast<float> (1.0 - std::exp (-1.0 / (0.005 * sampleRate)));
    duckRelease = static_cast<float> (1.0 - std::exp (-1.0 / (0.250 * sampleRate)));
    prepared = true;
    updateStructure();
    updateDecay();
    reset();
}

void RoomReverb::reset() noexcept
{
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        preDelays[channel].reset();
        earlyLines[channel].reset();
        lowCuts[channel].reset();
        highCuts[channel].reset();

        for (Allpass& diffuser : diffusers[channel])
            diffuser.reset();
    }

    for (std::size_t i = 0; i < numLines; ++i)
    {
        lines[i].reset();
        bassSplit[i].reset();
        damping[i].reset();
    }

    for (std::size_t i = 0; i < numModulated; ++i)
    {
        // Um je eine Viertelperiode versetzt starten.
        const double phase = 0.5 * std::numbers::pi * static_cast<double> (i);
        lfos[i].x = static_cast<float> (std::cos (phase));
        lfos[i].y = static_cast<float> (std::sin (phase));
    }

    duckEnvelope = 0.0f;
}

void RoomReverb::setSettings (const Settings& settings) noexcept
{
    if (settings == current)
        return;

    const bool structureChanged = settings.profile != current.profile || settings.size != current.size;
    const bool profileChanged = settings.profile != current.profile;
    current = settings;
    current.size = std::clamp (current.size, 0.5f, maxSize);
    current.decaySeconds = std::clamp (current.decaySeconds, 0.2f, 30.0f);
    current.bassDecay = std::clamp (current.bassDecay, 0.5f, 2.0f);

    if (! prepared)
        return;

    if (structureChanged)
        updateStructure();

    updateDecay();

    // Ein anderer Raum: Der alte Nachhall passt nicht zu den neuen Leitungslängen.
    if (profileChanged)
        reset();
}

void RoomReverb::updateStructure() noexcept
{
    const ProfileData& profile = dataFor (current.profile);
    const double size = static_cast<double> (current.size);

    // Leitungslängen: geometrisch zwischen kürzester und längster verteilt, auf Primzahlen gerundet.
    for (std::size_t i = 0; i < numLines; ++i)
    {
        const double position = static_cast<double> (i) / static_cast<double> (numLines - 1);
        const double ms = profile.minLineMs * std::pow (profile.maxLineMs / profile.minLineMs, position) * size;
        lineLengths[i] = static_cast<float> (nextPrime (static_cast<std::size_t> (ms * 0.001 * sampleRate) + i));
    }

    for (std::size_t channel = 0; channel < 2; ++channel)
        for (std::size_t i = 0; i < numDiffusers; ++i)
            diffusers[channel][i].setLength (static_cast<std::size_t> (
                (channel == 0 ? diffuserMsLeft[i] : diffuserMsRight[i]) * profile.diffuserScale * 0.001 * sampleRate));

    // Frühe Reflexionen: Zeiten wachsen geometrisch (anfangs dicht, dann weiter auseinander) mit
    // etwas Streuung; der Pegel fällt mit der Zeit; die Richtung wechselt.
    earlyTapCount = profile.earlyTaps;
    unsigned int random = profile.seed;
    const auto nextRandom = [&random]
    {
        random = random * 1664525u + 1013904223u;
        return static_cast<double> (random >> 8) / 16777216.0; // 0 bis 1
    };

    for (std::size_t i = 0; i < earlyTapCount; ++i)
    {
        const double position = static_cast<double> (i) / static_cast<double> (earlyTapCount - 1);
        const double jitter = 0.9 + 0.2 * nextRandom();
        const double ms =
            profile.earlyStartMs * std::pow (profile.earlyEndMs / profile.earlyStartMs, position) * jitter * size;
        const double gain = (0.9 - 0.65 * position) * (0.8 + 0.4 * nextRandom());
        const double pan = (i % 2 == 0 ? -1.0 : 1.0) * (0.3 + 0.6 * nextRandom()); // −1 links, +1 rechts
        const double angle = (pan + 1.0) * 0.25 * std::numbers::pi;

        earlyTaps[i] = { .delaySamples = static_cast<float> (std::max (1.0, ms * 0.001 * sampleRate)),
                         .gainLeft = static_cast<float> (gain * std::cos (angle) * (i % 4 < 2 ? 1.0 : -1.0)),
                         .gainRight = static_cast<float> (gain * std::sin (angle) * (i % 4 < 2 ? 1.0 : -1.0)),
                         .fromRight = i % 2 == 1 };
    }
}

void RoomReverb::updateDecay() noexcept
{
    const ProfileData& profile = dataFor (current.profile);
    preDelaySamples = static_cast<float> (
        std::max (1.0, std::clamp (static_cast<double> (current.preDelayMs), 0.0, maxPreDelayMs) * 0.001 * sampleRate));
    diffusionGain = std::min (0.85f, 0.75f * std::clamp (current.diffusion, 0.0f, 1.0f) * profile.diffusionScale);
    modulationDepthSamples =
        static_cast<float> (static_cast<double> (std::clamp (current.modulation, 0.0f, 1.0f)) *
                            static_cast<double> (profile.modulationScale) * 0.5 * maxModulationMs * 0.001 * sampleRate);

    const float balance = std::clamp (current.earlyLevel, 0.0f, 1.0f);
    earlyGain = std::min (1.0f, 2.0f * balance) * profile.earlyLevel;
    lateGain = std::min (1.0f, 2.0f * (1.0f - balance));

    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        lowCuts[channel].setCutoff (current.lowCutHz);
        highCuts[channel].setCutoff (current.highCutHz);
    }

    for (std::size_t i = 0; i < numLines; ++i)
    {
        // −60 dB nach der Nachhallzeit: je Umlauf der passende Bruchteil davon.
        const double exponent = -3.0 * static_cast<double> (lineLengths[i]) / sampleRate;
        midGains[i] = static_cast<float> (std::pow (10.0, exponent / static_cast<double> (current.decaySeconds)));
        lowGains[i] = static_cast<float> (
            std::pow (10.0, exponent / static_cast<double> (current.decaySeconds * current.bassDecay)));
        damping[i].setCutoff (current.dampingHz);
    }
}

void RoomReverb::process (std::span<const float> inLeft,
                          std::span<const float> inRight,
                          std::span<float> outLeft,
                          std::span<float> outRight) noexcept
{
    const std::size_t count = std::min ({ inLeft.size(), inRight.size(), outLeft.size(), outRight.size() });
    const float width = std::clamp (current.width, 0.0f, 1.0f);
    const float ducking = std::clamp (current.ducking, 0.0f, 1.0f);
    const bool freeze = current.freeze;
    constexpr float inputGain = 0.35f;
    constexpr float outputGain = 0.25f;

    std::array<float, numLines> values {};

    for (std::size_t n = 0; n < count; ++n)
    {
        // Ducking misst das trockene Signal.
        const float level = std::max (std::abs (inLeft[n]), std::abs (inRight[n]));
        duckEnvelope += (level > duckEnvelope ? duckAttack : duckRelease) * (level - duckEnvelope);

        // Eingang je Kanal: Vorverzögerung, Low-Cut.
        std::array<float, 2> input { inLeft[n], inRight[n] };

        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            preDelays[channel].push (input[channel]);
            input[channel] = lowCuts[channel].processSample (preDelays[channel].read (preDelaySamples));
            earlyLines[channel].push (input[channel]);
        }

        // Frühe Reflexionen aus den Abgriffen.
        float earlyLeft = 0.0f;
        float earlyRight = 0.0f;

        for (std::size_t i = 0; i < earlyTapCount; ++i)
        {
            const EarlyTap& tap = earlyTaps[i];
            const float sample = earlyLines[tap.fromRight ? 1 : 0].read (tap.delaySamples);
            earlyLeft += tap.gainLeft * sample;
            earlyRight += tap.gainRight * sample;
        }

        // Diffusion: Allpässe verschmieren den Einschwinger, bevor er in den Nachhall geht.
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            for (Allpass& diffuser : diffusers[channel])
                input[channel] = diffuser.processSample (input[channel], diffusionGain);

            input[channel] = freeze ? 0.0f : input[channel] * inputGain;
        }

        // Leitungen lesen (vier davon moduliert) und je Frequenzbereich dämpfen.
        for (std::size_t i = 0; i < numLines; ++i)
            values[i] = lines[i].read (lineLengths[i]);

        for (std::size_t m = 0; m < numModulated; ++m)
        {
            Lfo& lfo = lfos[m];
            const float x = lfo.x * lfo.cosStep - lfo.y * lfo.sinStep;
            lfo.y = lfo.x * lfo.sinStep + lfo.y * lfo.cosStep;
            lfo.x = x;
            const std::size_t line = modulatedLines[m];
            values[line] = lines[line].read (lineLengths[line] + modulationDepthSamples * (1.0f + lfo.y));
        }

        float lateLeft = 0.0f;
        float lateRight = 0.0f;

        for (std::size_t i = 0; i < numLines; ++i)
        {
            if (! freeze)
            {
                const float low = bassSplit[i].processSample (values[i]);
                values[i] = damping[i].processSample (lowGains[i] * low + midGains[i] * (values[i] - low));
            }

            lateLeft += leftSigns[i] * values[i];
            lateRight += rightSigns[i] * values[i];
        }

        // Jede Leitung in jede zurück; links speist die geraden, rechts die ungeraden Leitungen.
        hadamard (values);

        for (std::size_t i = 0; i < numLines; ++i)
            lines[i].push (values[i] + (i % 4 < 2 ? 1.0f : -1.0f) * input[i % 2]);

        float left = earlyGain * earlyLeft + lateGain * outputGain * lateLeft;
        float right = earlyGain * earlyRight + lateGain * outputGain * lateRight;
        left = highCuts[0].processSample (left);
        right = highCuts[1].processSample (right);

        const float duckGain = 1.0f / (1.0f + ducking * 12.0f * duckEnvelope);
        const float mid = 0.5f * (left + right);
        const float side = 0.5f * (left - right) * width;
        outLeft[n] = (mid + side) * duckGain;
        outRight[n] = (mid - side) * duckGain;
    }
}

} // namespace fk::dsp::reverb
