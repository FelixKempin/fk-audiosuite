#include "fk/dsp/pitch/NoteCorrection.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fk::dsp::pitch
{

namespace
{
/// Gleitender Mittelwert über ±radius Werte, an den Rändern mit dem, was da ist.
std::vector<float> movingAverage (const std::vector<float>& values, std::size_t radius)
{
    if (radius == 0 || values.empty())
        return values;

    std::vector<float> result (values.size());

    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const std::size_t first = i > radius ? i - radius : 0;
        const std::size_t last = std::min (values.size() - 1, i + radius);
        float sum = 0.0f;

        for (std::size_t j = first; j <= last; ++j)
            sum += values[j];

        result[i] = sum / static_cast<float> (last - first + 1);
    }

    return result;
}

/// Wie stark das Geradeziehen an der Stelle u (0 bis 1 über die Note) wirkt: 1 in der Mitte,
/// über die ausgenommenen Ränder weich auf 0.
float straightenWeight (float u, float keepStart, float keepEnd)
{
    const auto fade = [] (float position, float keep)
    {
        if (keep <= 0.0f || position >= keep)
            return 1.0f;

        return 0.5f - 0.5f * std::cos (std::numbers::pi_v<float> * position / keep);
    };

    return fade (u, std::clamp (keepStart, 0.0f, 0.5f)) * fade (1.0f - u, std::clamp (keepEnd, 0.0f, 0.5f));
}
} // namespace

CorrectionCurve computeCorrection (const PitchCurve& curve,
                                   std::span<const Note> notes,
                                   std::span<const NoteEdit> edits,
                                   double transitionSeconds)
{
    const std::size_t frames = curve.size();
    CorrectionCurve correction { std::vector<float> (frames, 1.0f),
                                 std::vector<float> (frames, 1.0f),
                                 std::vector<float> (frames, 1.0f) };
    std::vector<float> offset (frames, 0.0f); // Korrektur in Halbtönen je Frame

    for (std::size_t n = 0; n < notes.size(); ++n)
    {
        const Note& note = notes[n];
        const NoteEdit edit = n < edits.size() ? edits[n] : NoteEdit {};
        const std::size_t length = note.length();

        if (length == 0 || note.endFrame > frames)
            continue;

        // Abweichung der gesungenen Kurve vom Mittel der Note.
        std::vector<float> deviation (length);

        for (std::size_t i = 0; i < length; ++i)
            deviation[i] = curve.isVoiced (note.firstFrame + i)
                               ? curve.semitones (note.firstFrame + i) - note.centreSemitones
                               : 0.0f;

        const auto smoothRadius =
            static_cast<std::size_t> (0.5 * static_cast<double> (edit.smoothMs) * 0.001 / curve.hopSeconds);
        const std::vector<float> smoothed = movingAverage (deviation, smoothRadius);

        const float moved = note.centreSemitones + edit.shiftSemitones;
        const float centre = moved + std::clamp (edit.quantize, 0.0f, 1.0f) * (std::round (moved) - moved);
        const float formant = std::pow (2.0f, edit.formantSemitones / 12.0f);
        const float gain = std::pow (10.0f, edit.gainDb / 20.0f);

        for (std::size_t i = 0; i < length; ++i)
        {
            const float u = length > 1 ? static_cast<float> (i) / static_cast<float> (length - 1) : 0.5f;
            const float weight = straightenWeight (u, edit.keepStart, edit.keepEnd);
            const float shaped = smoothed[i] * (1.0f - std::clamp (edit.straighten, 0.0f, 1.0f) * weight);
            const float tilt = (edit.tiltStartCents * (1.0f - u) + edit.tiltEndCents * u) * 0.01f;
            const float target = centre + shaped + tilt;
            const std::size_t frame = note.firstFrame + i;

            if (curve.isVoiced (frame))
                offset[frame] = target - curve.semitones (frame);

            correction.formantRatio[frame] = formant;
            correction.gain[frame] = gain;
        }
    }

    // Übergänge: die Korrektur innerhalb jedes zusammenhängenden Stücks über die Notengrenzen
    // hinweg mitteln, damit sie nicht springt. Innerhalb einer Note ändert das kaum etwas.
    const auto radius = static_cast<std::size_t> (0.5 * transitionSeconds / curve.hopSeconds);
    std::size_t frame = 0;

    while (frame < frames)
    {
        if (! curve.isVoiced (frame))
        {
            ++frame;
            continue;
        }

        std::size_t end = frame;

        while (curve.isVoiced (end))
            ++end;

        // Nur über Notengrenzen glätten: Werte, in deren Nachbarschaft keine Grenze liegt, bleiben genau.
        std::vector<bool> nearBoundary (end - frame, false);

        for (const Note& note : notes)
            for (const std::size_t boundary : { note.firstFrame, note.endFrame })
                if (boundary > frame && boundary < end)
                    for (std::size_t i = boundary > frame + radius ? boundary - radius : frame;
                         i < std::min (end, boundary + radius);
                         ++i)
                        nearBoundary[i - frame] = true;

        const std::vector<float> run (offset.begin() + static_cast<std::ptrdiff_t> (frame),
                                      offset.begin() + static_cast<std::ptrdiff_t> (end));
        const std::vector<float> blended = movingAverage (run, radius);

        for (std::size_t i = frame; i < end; ++i)
            correction.pitchRatio[i] =
                std::pow (2.0f, (nearBoundary[i - frame] ? blended[i - frame] : run[i - frame]) / 12.0f);

        frame = end;
    }

    return correction;
}

std::vector<float> correctedSemitones (const PitchCurve& curve, const CorrectionCurve& correction)
{
    std::vector<float> result (curve.size(), 0.0f);

    for (std::size_t frame = 0; frame < curve.size(); ++frame)
        if (curve.isVoiced (frame) && frame < correction.pitchRatio.size())
            result[frame] = curve.semitones (frame) + 12.0f * std::log2 (correction.pitchRatio[frame]);

    return result;
}

} // namespace fk::dsp::pitch
