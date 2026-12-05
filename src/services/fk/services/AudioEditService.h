#pragma once

#include "fk/core/Result.h"
#include "fk/dsp/pitch/NoteCorrection.h"
#include "fk/dsp/pitch/NoteSegmenter.h"
#include "fk/dsp/pitch/PitchCurve.h"
#include "fk/dsp/warp/WarpMap.h"
#include "fk/services/ProjectService.h"

#include <map>
#include <memory>
#include <vector>

namespace fk::services
{

/// Tonhöhenverlauf und Noten einer Aufnahme, wie der Sample-Editor sie zeigt.
struct PitchAnalysis
{
    dsp::pitch::PitchCurve curve;
    std::vector<dsp::pitch::Note> notes;
    double lengthSeconds = 0.0;
};

/// Bearbeitung von Audio-Clips in der Zeit (Warp) und in der Tonhöhe (Noten), die Dienste hinter
/// dem Sample-Editor. Clips werden über ihre Kennung angesprochen.
///
/// Warp: Marker heften Stellen der Aufnahme an neue Zeiten; das Strecken macht die Engine
/// (Tracktion WarpTime) beim Abspielen. Alle Zeiten sind Sekunden in der Quelldatei, nicht im Clip.
///
/// Tonhöhe: Die Aufnahme wird in Noten zerlegt; je Note gibt es eine Einstellung
/// (dsp::pitch::NoteEdit). Angewandt wird immer auf die unberührte Originaldatei: Das Ergebnis
/// kommt als neue Datei nach Audio/, der Clip zeigt darauf, und Originaldatei und Einstellungen
/// stehen im Clip. So lässt sich jede Note später wieder ändern oder alles zurücknehmen, ohne dass
/// sich Bearbeitung auf Bearbeitung stapelt.
class AudioEditService final
{
public:
    explicit AudioEditService (ProjectService& projectService);

    // ----- Warp ---------------------------------------------------------------------------------

    /// Einschwinger der Aufnahme (Sekunden in der Quelldatei). sensitivity 0 bis 1.
    [[nodiscard]] core::Result<std::vector<double>> detectOnsets (const juce::String& clipId,
                                                                  float sensitivity = 0.5f) const;

    /// Länge der Aufnahme des Clips in Sekunden (die Quellzeit der Marker läuft von 0 bis hierhin); 0 ohne Clip.
    [[nodiscard]] double getSourceLengthSeconds (const juce::String& clipId) const;

    /// Wo das Ende der Aufnahme nach dem Verbiegen liegt; ohne Warp die Länge der Aufnahme.
    [[nodiscard]] double getWarpedLengthSeconds (const juce::String& clipId) const;

    /// Die Warp-Marker des Clips ohne die festen Enden; leer, wenn der Clip nicht verbogen ist.
    [[nodiscard]] core::Result<std::vector<dsp::warp::WarpMarker>> getWarpMarkers (const juce::String& clipId) const;

    /// Setzt alle Warp-Marker (ein Undo-Schritt) und schaltet das Verbiegen ein. Fehler, wenn sie
    /// sich überholen oder einen Abschnitt mehr als vierfach strecken oder stauchen.
    [[nodiscard]] core::Result<void> setWarpMarkers (const juce::String& clipId,
                                                     std::vector<dsp::warp::WarpMarker> markers);

    /// Nimmt alle Marker weg; der Clip spielt wieder unverbogen.
    [[nodiscard]] core::Result<void> clearWarp (const juce::String& clipId);

    /// Audio quantisieren: Marker auf alle Einschwinger, zum Raster gezogen. gridSeconds ist der
    /// Rasterabstand (z. B. eine Sechzehntel im Projekttempo), gridOffsetSeconds die Lage der ersten
    /// Linie in der Quelldatei. Liefert die Zahl der gesetzten Marker.
    [[nodiscard]] core::Result<int> quantizeAudio (const juce::String& clipId,
                                                   double gridSeconds,
                                                   double gridOffsetSeconds = 0.0,
                                                   float strength = 1.0f,
                                                   float sensitivity = 0.5f);

    // ----- Tonhöhe ------------------------------------------------------------------------------

    /// Tonhöhenverlauf und Noten der Originalaufnahme des Clips. Das Ergebnis wird je Datei
    /// zwischengespeichert; die Analyse einer Minute dauert einige Sekunden.
    [[nodiscard]] core::Result<std::shared_ptr<const PitchAnalysis>> analysePitch (const juce::String& clipId) const;

    /// Die gespeicherten Einstellungen je Note (so viele wie Noten; ohne Bearbeitung alle neutral).
    [[nodiscard]] core::Result<std::vector<dsp::pitch::NoteEdit>> getPitchEdits (const juce::String& clipId) const;

    /// Wendet die Einstellungen auf die Originalaufnahme an und lässt den Clip auf das Ergebnis
    /// zeigen (ein Undo-Schritt). Sind alle Einstellungen neutral, zeigt der Clip wieder auf das Original.
    [[nodiscard]] core::Result<void> applyPitchEdits (const juce::String& clipId,
                                                      const std::vector<dsp::pitch::NoteEdit>& edits);

    /// Die Originaldatei des Clips: die vor der Tonhöhenbearbeitung, sonst die aktuelle.
    [[nodiscard]] juce::File getOriginalFile (const juce::String& clipId) const;

private:
    [[nodiscard]] te::WaveAudioClip* findAudioClip (const juce::String& clipId) const;
    [[nodiscard]] core::Result<void> checkEditable (te::WaveAudioClip& clip) const;
    [[nodiscard]] juce::File originalFileOf (te::WaveAudioClip& clip) const;

    ProjectService& projectService;
    mutable std::map<juce::String, std::shared_ptr<const PitchAnalysis>>
        analyses; ///< Schlüssel: Pfad und Änderungszeit
};

} // namespace fk::services
