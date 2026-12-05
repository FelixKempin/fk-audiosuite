#include "fk/dsp/pitch/PsolaShifter.h"

#include "fk/dsp/filters/Biquad.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::pitch
{

namespace
{
constexpr double unvoicedSpacingSeconds = 0.005;
constexpr float minimumWindowSum = 0.05f;

/// Wert einer Kurve zum Zeitpunkt eines Samples (nächster Frame).
float valueAt (const std::vector<float>& values, std::size_t sample, double samplesPerFrame, float fallback)
{
    if (values.empty())
        return fallback;

    const auto frame =
        std::min (values.size() - 1, static_cast<std::size_t> (static_cast<double> (sample) / samplesPerFrame + 0.5));
    return values[frame];
}

/// Lineare Interpolation; außerhalb des Signals 0.
float sampleAt (std::span<const float> signal, double position)
{
    if (position < 0.0 || position >= static_cast<double> (signal.size() - 1))
        return 0.0f;

    const auto index = static_cast<std::size_t> (position);
    const auto fraction = static_cast<float> (position - static_cast<double> (index));
    return signal[index] + fraction * (signal[index + 1] - signal[index]);
}

/// Pitch-Marken: im Ton eine je Periode auf der Spitze der (tiefpassgefilterten) Welle, sonst in
/// festem Abstand.
std::vector<std::size_t> findMarks (std::span<const float> mono, double sampleRate, const PitchCurve& curve)
{
    // Tiefpass: Die Spitze der Grundwelle soll gewinnen, nicht ein Oberton oder Rauschen.
    filters::Biquad<float> lowPass;
    lowPass.setCoefficients (
        filters::Biquad<float>::makeCoefficients (filters::FilterType::lowPass, sampleRate, 900.0, 0.707));
    std::vector<float> smooth (mono.size());

    for (std::size_t i = 0; i < mono.size(); ++i)
        smooth[i] = lowPass.processSample (mono[i]);

    const double samplesPerFrame = curve.hopSeconds * sampleRate;
    const auto unvoicedSpacing =
        std::max<std::size_t> (8, static_cast<std::size_t> (unvoicedSpacingSeconds * sampleRate));
    const auto peakIn = [&smooth] (std::size_t from, std::size_t to)
    {
        to = std::min (to, smooth.size());
        from = std::min (from, to);
        return to > from
                   ? static_cast<std::size_t> (std::max_element (smooth.begin() + static_cast<std::ptrdiff_t> (from),
                                                                 smooth.begin() + static_cast<std::ptrdiff_t> (to)) -
                                               smooth.begin())
                   : from;
    };

    std::vector<std::size_t> marks;
    std::size_t position = 0;
    bool previousVoiced = false;

    while (position < mono.size())
    {
        const float frequency = valueAt (curve.frequencyHz, position, samplesPerFrame, 0.0f);

        if (frequency <= 0.0f)
        {
            marks.push_back (position);
            position += unvoicedSpacing;
            previousVoiced = false;
            continue;
        }

        const auto period = static_cast<std::size_t> (sampleRate / static_cast<double> (frequency));

        // Erste Marke eines Tons: die höchste Spitze der ersten Periode. Danach: die Spitze rund
        // eine Periode hinter der letzten Marke (±25 %), so bleiben die Marken auf derselben Stelle der Welle.
        const std::size_t mark = previousVoiced && ! marks.empty()
                                     ? peakIn (marks.back() + period * 3 / 4, marks.back() + period * 5 / 4 + 1)
                                     : peakIn (position, position + period);

        if (! marks.empty() && mark <= marks.back())
        {
            position = marks.back() + std::max<std::size_t> (1, period / 2);
            previousVoiced = false;
            continue;
        }

        marks.push_back (mark);
        position = mark + 1;
        previousVoiced = true;

        // Der nächste Suchbereich beginnt eine Dreiviertelperiode weiter; ob dort noch Ton ist, zeigt die Kurve.
        if (valueAt (curve.frequencyHz, mark + period, samplesPerFrame, 0.0f) <= 0.0f)
        {
            position = mark + period;
            previousVoiced = false;
        }
    }

    return marks;
}
} // namespace

PsolaResult psolaShift (std::span<const std::span<const float>> channels,
                        double sampleRate,
                        const PitchCurve& curve,
                        const CorrectionCurve& correction)
{
    PsolaResult result;

    if (channels.empty() || channels[0].empty())
        return result;

    const std::size_t length = channels[0].size();
    std::vector<float> mono (length, 0.0f);

    for (const auto& channel : channels)
        for (std::size_t i = 0; i < std::min (length, channel.size()); ++i)
            mono[i] += channel[i] / static_cast<float> (channels.size());

    result.marks = findMarks (mono, sampleRate, curve);
    const auto& marks = result.marks;
    result.channels.assign (channels.size(), std::vector<float> (length, 0.0f));
    std::vector<float> windowSum (length, 0.0f);
    const double samplesPerFrame = curve.hopSeconds * sampleRate;

    if (marks.size() < 2)
    {
        for (std::size_t c = 0; c < channels.size(); ++c)
            std::copy_n (channels[c].begin(), std::min (length, channels[c].size()), result.channels[c].begin());

        return result;
    }

    // Abstand einer Marke zur nächsten (die lokale Periode); die letzte übernimmt den der vorletzten.
    const auto periodAt = [&marks] (std::size_t index)
    {
        return static_cast<double> (index + 1 < marks.size() ? marks[index + 1] - marks[index]
                                                             : marks[index] - marks[index - 1]);
    };

    double synthesis = static_cast<double> (marks.front());
    std::size_t nearest = 0;

    while (synthesis < static_cast<double> (length))
    {
        // Die Analysemarke, die dem Ausgabezeitpunkt am nächsten liegt: Ausgabe und Eingang laufen
        // gleich schnell, die Länge bleibt.
        while (nearest + 1 < marks.size() && std::abs (static_cast<double> (marks[nearest + 1]) - synthesis) <=
                                                 std::abs (static_cast<double> (marks[nearest]) - synthesis))
            ++nearest;

        const double period = periodAt (nearest);
        const auto here = static_cast<std::size_t> (std::max (0.0, synthesis));
        const bool voiced = valueAt (curve.frequencyHz, marks[nearest], samplesPerFrame, 0.0f) > 0.0f;
        const double ratio =
            voiced ? std::clamp (
                         static_cast<double> (valueAt (correction.pitchRatio, here, samplesPerFrame, 1.0f)), 0.25, 4.0)
                   : 1.0;
        const double formant =
            voiced ? std::clamp (
                         static_cast<double> (valueAt (correction.formantRatio, here, samplesPerFrame, 1.0f)), 0.5, 2.0)
                   : 1.0;

        // Ein Stück von zwei Perioden um die Marke, mit Hann-Fenster; beim Formantverschieben gestaucht oder gedehnt.
        const double half = period / formant;
        const auto first = static_cast<std::ptrdiff_t> (std::ceil (synthesis - half));
        const auto last = static_cast<std::ptrdiff_t> (std::floor (synthesis + half));

        for (std::ptrdiff_t n = std::max<std::ptrdiff_t> (0, first);
             n <= last && n < static_cast<std::ptrdiff_t> (length);
             ++n)
        {
            const double offset = static_cast<double> (n) - synthesis;
            const auto window = static_cast<float> (0.5 + 0.5 * std::cos (std::numbers::pi * offset / half));
            const double source = static_cast<double> (marks[nearest]) + offset * formant;
            windowSum[static_cast<std::size_t> (n)] += window;

            for (std::size_t c = 0; c < channels.size(); ++c)
                result.channels[c][static_cast<std::size_t> (n)] += window * sampleAt (channels[c], source);
        }

        synthesis += std::max (1.0, period / ratio);
    }

    // Die Fenster überlappen je nach Abstand verschieden dicht: durch ihre Summe teilen. Wo keine
    // Stücke liegen (ganz am Anfang), bleibt das Original.
    for (std::size_t n = 0; n < length; ++n)
    {
        const float gain = valueAt (correction.gain, n, samplesPerFrame, 1.0f);

        for (std::size_t c = 0; c < channels.size(); ++c)
        {
            const float original = n < channels[c].size() ? channels[c][n] : 0.0f;
            result.channels[c][n] =
                (windowSum[n] > minimumWindowSum ? result.channels[c][n] / windowSum[n] : original) * gain;
        }
    }

    return result;
}

} // namespace fk::dsp::pitch
