#pragma once

#include "fk/dsp/pitch/PitchCurve.h"

#include <cstddef>
#include <vector>

namespace fk::dsp::pitch
{

/// Eine erkannte Note: ein Stück der Tonhöhenkurve, das um eine Tonhöhe kreist.
struct Note
{
    std::size_t firstFrame = 0;
    std::size_t endFrame = 0;     ///< erster Frame nach der Note
    float centreSemitones = 0.0f; ///< mittlere Tonhöhe (Median) als MIDI-Notennummer, z. B. 68,7

    [[nodiscard]] std::size_t length() const noexcept { return endFrame - firstFrame; }
};

struct SegmentationOptions
{
    float splitSemitones = 0.7f;  ///< so weit muss die Tonhöhe vom Mittel der Note wegwandern
    double splitSeconds = 0.035;  ///< und so lange dort bleiben, damit eine neue Note beginnt
    double minNoteSeconds = 0.06; ///< kürzere Stücke werden der Nachbarnote zugeschlagen
};

/// Zerlegt eine Tonhöhenkurve in Noten (die Balken über der Wellenform).
///
/// Jedes zusammenhängende Stück mit Ton wird durchlaufen. Solange die Tonhöhe um das Mittel der
/// laufenden Note schwankt (Vibrato, Anschleifen), gehört sie dazu. Wandert sie um mehr als
/// splitSemitones weg und bleibt dort, beginnt an der Stelle eine neue Note. Ein kurzer Ausreißer
/// (Schleifer, Triller) teilt nicht. Sehr kurze Stücke gehen in der Nachbarnote auf.
[[nodiscard]] std::vector<Note> segmentNotes (const PitchCurve& curve, const SegmentationOptions& options = {});

} // namespace fk::dsp::pitch
