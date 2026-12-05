#include "fk/dsp/pitch/PitchCurve.h"

#include "fk/dsp/analysis/PitchEstimate.h"
#include "fk/dsp/filters/Biquad.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::pitch
{

float PitchCurve::semitones (std::size_t frame) const noexcept
{
    return isVoiced (frame) ? 69.0f + 12.0f * std::log2 (frequencyHz[frame] / 440.0f) : 0.0f;
}

PitchCurve analysePitch (std::span<const float> mono, double sampleRate, const PitchAnalysisOptions& options)
{
    PitchCurve curve;
    curve.hopSeconds = options.hopSeconds;

    if (mono.empty() || sampleRate <= 0.0)
        return curve;

    // Auf die halbe Abtastrate: Tiefpass, dann jedes zweite Sample.
    const double rate = sampleRate * 0.5;
    filters::Biquad<float> lowPass;
    lowPass.setCoefficients (filters::Biquad<float>::makeCoefficients (
        filters::FilterType::lowPass, sampleRate, std::min (5000.0, sampleRate * 0.2), 0.707));
    std::vector<float> half (mono.size() / 2);

    for (std::size_t i = 0; i < mono.size(); ++i)
    {
        const float filtered = lowPass.processSample (mono[i]);

        if (i % 2 == 1)
            half[i / 2] = filtered;
    }

    const auto window = static_cast<std::size_t> (2.5 * rate / options.minHz);
    const double hop = options.hopSeconds * rate;
    const auto frames = static_cast<std::size_t> (static_cast<double> (half.size()) / hop);
    curve.frequencyHz.assign (frames, 0.0f);
    std::vector<float> scratch (static_cast<std::size_t> (rate / options.minHz) + 8);

    for (std::size_t frame = 0; frame < frames; ++frame)
    {
        // Das Fenster liegt mittig um den Zeitpunkt des Frames.
        const auto centre = static_cast<std::size_t> (static_cast<double> (frame) * hop);
        const std::size_t start = centre > window / 2 ? centre - window / 2 : 0;

        if (start + window > half.size())
            break;

        const auto estimate = analysis::estimatePitch (
            { half.data() + start, window }, rate, options.minHz, options.maxHz, scratch, options.clarityThreshold);
        curve.frequencyHz[frame] = estimate.frequencyHz;
    }

    auto& hz = curve.frequencyHz;

    // Oktavsprünge: ein Wert, der um den Faktor 2 neben beiden Nachbarn liegt, wird angeglichen.
    for (std::size_t i = 1; i + 1 < hz.size(); ++i)
    {
        if (hz[i] <= 0.0f || hz[i - 1] <= 0.0f || hz[i + 1] <= 0.0f)
            continue;

        const float neighbours = 0.5f * (hz[i - 1] + hz[i + 1]);

        for (const float factor : { 2.0f, 0.5f })
            if (std::abs (hz[i] * factor / neighbours - 1.0f) < 0.08f && std::abs (hz[i] / neighbours - 1.0f) > 0.3f)
                hz[i] *= factor;
    }

    // Einzelne Werte in einer Pause weg, einzelne Lücken im Ton füllen.
    for (std::size_t i = 1; i + 1 < hz.size(); ++i)
    {
        if (hz[i] > 0.0f && hz[i - 1] <= 0.0f && hz[i + 1] <= 0.0f)
            hz[i] = 0.0f;
        else if (hz[i] <= 0.0f && hz[i - 1] > 0.0f && hz[i + 1] > 0.0f)
            hz[i] = 0.5f * (hz[i - 1] + hz[i + 1]);
    }

    return curve;
}

} // namespace fk::dsp::pitch
