#include "fk/dsp/analysis/OnsetDetector.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::analysis
{

namespace
{
constexpr double frameSeconds = 0.005;
constexpr double hopSeconds = 0.00133;
constexpr double historySeconds = 0.010;
constexpr double minSpacingSeconds = 0.050;
constexpr float silenceDb = -70.0f;
constexpr float riseStartDb = 3.0f; ///< der Anstieg beginnt, wo die Energie 3 dB über dem Stand davor liegt
} // namespace

std::vector<double> detectOnsets (std::span<const float> mono, double sampleRate, float sensitivity)
{
    std::vector<double> onsets;
    const auto frame = std::max<std::size_t> (16, static_cast<std::size_t> (frameSeconds * sampleRate));
    const auto hop = std::max<std::size_t> (4, static_cast<std::size_t> (hopSeconds * sampleRate));

    if (mono.size() < frame * 2)
        return onsets;

    // Energie je Stück in dB, aus der Differenz benachbarter Samples (betont Höhen).
    const std::size_t frames = (mono.size() - frame) / hop;
    std::vector<float> level (frames);

    for (std::size_t n = 0; n < frames; ++n)
    {
        double sum = 0.0;

        for (std::size_t i = n * hop + 1; i < n * hop + frame; ++i)
        {
            const double difference = static_cast<double> (mono[i]) - static_cast<double> (mono[i - 1]);
            sum += difference * difference;
        }

        level[n] = static_cast<float> (10.0 * std::log10 (sum / static_cast<double> (frame) + 1e-12));
    }

    // Anstieg gegen das Mittel der letzten 10 ms.
    const auto history = std::max<std::size_t> (2, static_cast<std::size_t> (historySeconds / hopSeconds));
    const auto frameHops =
        std::max<std::size_t> (1, frame / hop); // so viele Stücke überlappen den Anfang eines Anschlags
    std::vector<float> rise (frames, 0.0f);

    for (std::size_t n = history + frameHops; n < frames; ++n)
    {
        float mean = 0.0f;

        for (std::size_t i = n - history - frameHops; i < n - frameHops; ++i)
            mean += std::max (level[i], silenceDb);

        rise[n] = level[n] > silenceDb ? std::max (0.0f, level[n] - mean / static_cast<float> (history)) : 0.0f;
    }

    const float threshold = 12.0f - 9.0f * std::clamp (sensitivity, 0.0f, 1.0f);
    const auto spacing = std::max<std::size_t> (1, static_cast<std::size_t> (minSpacingSeconds / hopSeconds));

    for (std::size_t n = history + frameHops; n < frames; ++n)
    {
        if (rise[n] < threshold)
            continue;

        // Nur das stärkste Stück in seiner Umgebung zählt.
        const std::size_t first = n > spacing ? n - spacing : 0;
        const std::size_t last = std::min (frames - 1, n + spacing);
        bool strongest = true;

        for (std::size_t i = first; i <= last && strongest; ++i)
            strongest = rise[i] < rise[n] || (rise[i] == rise[n] && i >= n);

        if (! strongest)
            continue;

        // Zurück zum Beginn des Anstiegs.
        const float before = level[n] - rise[n];
        std::size_t start = n;

        while (start > first && level[start - 1] > before + riseStartDb)
            --start;

        // Das Stück start ist das erste, das den Anschlag enthält: Er liegt an dessen Ende.
        const double seconds = static_cast<double> (start * hop + frame) / sampleRate - hopSeconds;

        if (onsets.empty() || seconds - onsets.back() >= minSpacingSeconds)
            onsets.push_back (std::max (0.0, seconds));
    }

    return onsets;
}

} // namespace fk::dsp::analysis
