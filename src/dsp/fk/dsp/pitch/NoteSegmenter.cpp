#include "fk/dsp/pitch/NoteSegmenter.h"

#include <algorithm>
#include <cmath>

namespace fk::dsp::pitch
{

namespace
{
/// Median der Tonhöhen in [first, end).
float medianSemitones (const PitchCurve& curve, std::size_t first, std::size_t end)
{
    std::vector<float> values;

    for (std::size_t frame = first; frame < end; ++frame)
        values.push_back (curve.semitones (frame));

    if (values.empty())
        return 0.0f;

    const auto middle = values.begin() + static_cast<std::ptrdiff_t> (values.size() / 2);
    std::nth_element (values.begin(), middle, values.end());
    return *middle;
}
} // namespace

std::vector<Note> segmentNotes (const PitchCurve& curve, const SegmentationOptions& options)
{
    std::vector<Note> notes;
    const auto splitFrames =
        std::max<std::size_t> (2, static_cast<std::size_t> (options.splitSeconds / curve.hopSeconds));
    const auto minFrames =
        std::max<std::size_t> (2, static_cast<std::size_t> (options.minNoteSeconds / curve.hopSeconds));
    std::size_t frame = 0;

    while (frame < curve.size())
    {
        if (! curve.isVoiced (frame))
        {
            ++frame;
            continue;
        }

        // Ein zusammenhängendes Stück mit Ton.
        std::size_t runEnd = frame;

        while (curve.isVoiced (runEnd))
            ++runEnd;

        const std::size_t firstNoteOfRun = notes.size();
        std::size_t noteStart = frame;

        while (noteStart < runEnd)
        {
            // Die Note wächst, bis die Tonhöhe splitFrames lang abseits ihres Mittels liegt.
            std::size_t end = std::min (runEnd, noteStart + splitFrames);
            std::size_t away = 0;

            while (end < runEnd)
            {
                const float centre = medianSemitones (curve, noteStart, end - away);
                away = std::abs (curve.semitones (end) - centre) > options.splitSemitones ? away + 1 : 0;
                ++end;

                if (away >= splitFrames)
                {
                    end -= away; // die neue Note beginnt, wo die Tonhöhe weggewandert ist
                    break;
                }
            }

            notes.push_back ({ noteStart, end, medianSemitones (curve, noteStart, end) });
            noteStart = end;
        }

        // Zu kurze Stücke innerhalb des zusammenhängenden Stücks dem Nachbarn zuschlagen.
        for (std::size_t i = firstNoteOfRun; i < notes.size();)
        {
            if (notes[i].length() >= minFrames || notes.size() - firstNoteOfRun < 2)
            {
                ++i;
                continue;
            }

            const std::size_t target = i > firstNoteOfRun ? i - 1 : i + 1;
            notes[target].firstFrame = std::min (notes[target].firstFrame, notes[i].firstFrame);
            notes[target].endFrame = std::max (notes[target].endFrame, notes[i].endFrame);
            notes[target].centreSemitones = medianSemitones (curve, notes[target].firstFrame, notes[target].endFrame);
            notes.erase (notes.begin() + static_cast<std::ptrdiff_t> (i));
            i = firstNoteOfRun;
        }

        // Ein alleinstehendes, sehr kurzes Stück (Knacken, Atmer mit Ton) ist keine Note.
        if (notes.size() - firstNoteOfRun == 1 && notes.back().length() < minFrames)
            notes.pop_back();

        frame = runEnd;
    }

    return notes;
}

} // namespace fk::dsp::pitch
