#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace fk::dsp::pitch
{

/// Tonhöhenverlauf einer einstimmigen Aufnahme: alle hopSeconds ein Wert.
struct PitchCurve
{
    double hopSeconds = 0.005;
    std::vector<float> frequencyHz; ///< 0 = kein Ton (Pause, Konsonant, Geräusch)

    [[nodiscard]] std::size_t size() const noexcept { return frequencyHz.size(); }
    [[nodiscard]] bool isVoiced (std::size_t frame) const noexcept
    {
        return frame < frequencyHz.size() && frequencyHz[frame] > 0.0f;
    }

    /// Tonhöhe eines Frames in Halbtönen (MIDI-Notennummer, 69 = A4 mit 440 Hz); 0, wenn kein Ton.
    [[nodiscard]] float semitones (std::size_t frame) const noexcept;
};

struct PitchAnalysisOptions
{
    double minHz = 60.0;   ///< tiefster gesuchter Ton (tiefe Männerstimme: 65 Hz)
    double maxHz = 1200.0; ///< höchster (Sopran: gut 1000 Hz)
    double hopSeconds = 0.005;
    float clarityThreshold = 0.75f;
};

/// Analysiert den Tonhöhenverlauf einer ganzen Aufnahme (offline).
///
/// Alle 5 ms wird ein Fenster von zweieinhalb Perioden des tiefsten Tons mit estimatePitch()
/// geschätzt (bei halber Abtastrate, das reicht für die Tonhöhe und spart drei Viertel der Zeit).
/// Danach wird aufgeräumt: einzelne Ausreißer um eine Oktave werden an ihre Nachbarn angeglichen,
/// einzelne Werte mitten in einer Pause und einzelne Lücken mitten im Ton entfernt.
///
/// Nicht für den Audio-Thread: allokiert und rechnet lange.
[[nodiscard]] PitchCurve
analysePitch (std::span<const float> mono, double sampleRate, const PitchAnalysisOptions& options = {});

} // namespace fk::dsp::pitch
