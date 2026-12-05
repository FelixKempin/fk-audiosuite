#pragma once

#include "fk/services/AudioEditService.h"
#include "fk/services/ClipService.h"
#include "fk/services/PreviewService.h"
#include "fk/services/TimelineService.h"
#include "fk/services/TransportService.h"
#include "fk/services/TrackService.h"
#include "fk/services/WaveformService.h"
#include "fk/ui/EditorRuler.h"
#include "fk/ui/IconButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace fk::ui
{

/// Sample-Editor in der unteren Zone: ein Audio-Clip groß, mit Abschnittswahl (ziehen), Zoom
/// (Strg+Rad, Buttons) und Bearbeitungen des Materials (Stille, Verstärken, Normalisieren, Fades,
/// Umkehren, Phase). Ohne Auswahl wirkt eine Bearbeitung auf den ganzen Clip. Jede Bearbeitung
/// schreibt eine neue Datei und ist ein Undo-Schritt (ClipService::processAudio).
///
/// Dazu zwei weitere Ansichten (AudioEditService):
/// Warp: Marker heften Stellen der Aufnahme an neue Zeiten. Doppelklick setzt oder entfernt einen
/// Marker, Ziehen verschiebt ihn; "Quantisieren" zieht alle Einschwinger zum Raster.
/// Tonhöhe: Die Aufnahme liegt als Notenbalken über einer Klaviatur. Balken ziehen verschiebt die
/// Note; die Regler stellen die gewählten Noten ein (ohne Auswahl alle). Mit eingeschaltetem
/// Vorhören klingt eine Note beim Anklicken und nach jeder Änderung.
///
/// Über der Wellenform liegt in allen Ansichten ein Lineal mit Takten und Projektzeit
/// (EditorRuler); die Abspielposition läuft als Strich mit und lässt sich im Lineal ziehen.
class SampleEditor final : public juce::Component, private services::TrackService::Listener, private juce::Timer
{
public:
    enum class Mode
    {
        edit,
        warp,
        pitch
    };

    /// Die Dienste, die der Editor braucht.
    struct Services
    {
        services::ClipService& clips;
        services::TrackService& tracks;
        services::WaveformService& waveforms;
        services::AudioEditService& audioEdit;
        services::TimelineService& timeline;
        services::TransportService& transport;
        services::PreviewService& preview;
    };

    explicit SampleEditor (Services services);
    ~SampleEditor() override;

    void setMode (Mode newMode);
    [[nodiscard]] Mode getMode() const noexcept { return mode; }

    /// Für Tests und Handbuchbilder: wo die Dinge liegen.
    [[nodiscard]] juce::Rectangle<int> getWaveformArea() const { return waveformArea(); }
    [[nodiscard]] int getNumWarpMarkers() const noexcept { return static_cast<int> (markers.size()); }
    [[nodiscard]] int getWarpMarkerX (int index) const;
    [[nodiscard]] int getNumNotes() const noexcept;
    [[nodiscard]] juce::Rectangle<int> getNoteBounds (int index) const;

    /// Diesen Clip zeigen; Spur über ihre Kennung, damit nichts ins Leere zeigt, wenn sie verschwindet.
    void setClip (const juce::String& trackId, const juce::String& clipId);

    std::function<void (const juce::String& message)> onError;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;
    void mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;

private:
    void tracksChanged() override;
    void contentChanged() override;
    void timerCallback() override;
    void auditionNote (std::size_t note);
    void refresh();
    void apply (services::ClipService::AudioProcess process, float gainDb = 0.0f);
    void showGainMenu();
    void zoom (double factor, double anchorSeconds);
    void zoomToFit();
    [[nodiscard]] std::optional<services::ClipInfo> currentClip() const;
    [[nodiscard]] juce::Rectangle<int> waveformArea() const;
    [[nodiscard]] double secondsAtX (int x) const;
    [[nodiscard]] int xForSeconds (double seconds) const;
    void updateInfoText();
    void updateControls();
    void drawWaveform (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour colour) const;
    void drawTimeAxis (juce::Graphics& g, juce::Rectangle<int> area) const;
    void reportError (const core::Error& error);

    // Zeiten: Clip-Zeit (was die Achse zeigt), verbogene Zeit (Datei nach dem Warp) und Quellzeit
    // (Stelle der Aufnahme). Ohne Warp sind die beiden letzten gleich.
    [[nodiscard]] double warpedOfClipTime (double clipSeconds) const;
    [[nodiscard]] double clipTimeOfWarped (double warpedSeconds) const;
    [[nodiscard]] double sourceOfClipTime (double clipSeconds) const;
    [[nodiscard]] double clipTimeOfSource (double sourceSeconds) const;

    // Warp
    void loadWarp();
    void rebuildWarpMap();
    void commitWarp();
    [[nodiscard]] std::vector<dsp::warp::WarpMarker> markersWithEnd() const;
    void findOnsets();
    void quantizeToGrid();
    [[nodiscard]] int markerAt (int x) const;
    void paintWarp (juce::Graphics& g, juce::Rectangle<int> area) const;

    // Tonhöhe
    void loadPitch();
    void updatePitchPreview();
    void commitPitch();
    void fitPitchRange();
    void pitchSliderChanged (std::size_t index);
    void updatePitchSliders();
    [[nodiscard]] std::vector<std::size_t> notesToEdit() const;
    [[nodiscard]] int noteAt (juce::Point<int> position) const;
    [[nodiscard]] float yForSemitones (float semitones) const;
    void paintPitch (juce::Graphics& g, juce::Rectangle<int> area) const;

    services::ClipService& clips;
    services::TrackService& tracks;
    services::WaveformService& waveforms;
    services::AudioEditService& audioEdit;
    services::TimelineService& timeline;
    services::TransportService& transport;
    services::PreviewService& preview;
    Mode mode = Mode::edit;
    EditorRuler ruler;
    std::optional<double> playheadClipSeconds; ///< Abspielposition in Clip-Zeit, leer = außerhalb des Clips
    juce::uint32 auditionStopAt = 0;           ///< Zeitpunkt (Millisekundenzähler), an dem das Vorhören endet; 0 = läuft nicht

    juce::String trackId;
    juce::String clipId;
    std::optional<services::ClipInfo> info; ///< Stand des letzten refresh(); leer = kein Clip
    juce::File shownFile;
    std::unique_ptr<juce::AudioThumbnailBase> thumbnail;

    double visibleStart = 0.0;                          ///< Clip-Zeit am linken Rand
    double visibleLength = 1.0;                         ///< sichtbare Clip-Zeit in Sekunden
    std::optional<std::pair<double, double>> selection; ///< Abschnitt in Clip-Zeit
    double dragAnchor = 0.0;

    IconButton silenceButton;
    IconButton gainButton;
    IconButton normalizeButton;
    IconButton fadeInButton;
    IconButton fadeOutButton;
    IconButton reverseButton;
    IconButton phaseButton;
    IconButton zoomInButton;
    IconButton zoomOutButton;
    IconButton zoomFitButton;
    juce::Label infoLabel;

    juce::TextButton editModeButton;
    juce::TextButton warpModeButton;
    juce::TextButton pitchModeButton;

    // Warp
    double sourceLength = 0.0;                   ///< Länge der Aufnahme in Sekunden
    double warpedEnd = 0.0;                      ///< wo das Ende der Aufnahme erklingt; bleibt beim Ziehen fest
    std::vector<dsp::warp::WarpMarker> markers;  ///< ohne die festen Enden
    dsp::warp::WarpMap warpMap { 0.0 };          ///< aus markers; Abbildung für die Anzeige
    std::vector<double> onsets;                  ///< gefundene Einschwinger (Quellzeit)
    int draggedMarker = -1;
    bool markerMoved = false;
    juce::TextButton findOnsetsButton;
    juce::TextButton quantizeButton;
    juce::TextButton clearWarpButton;
    juce::ComboBox gridBox;
    juce::Slider sensitivitySlider;
    juce::Slider strengthSlider;
    juce::Label sensitivityLabel;
    juce::Label strengthLabel;
    juce::Label gridLabel;

    // Tonhöhe
    static constexpr std::size_t numPitchSliders = 9;
    std::shared_ptr<const services::PitchAnalysis> analysis;
    std::vector<dsp::pitch::NoteEdit> edits;      ///< je Note, Stand der Anzeige
    std::vector<float> editedSemitones;           ///< Kurve nach der Korrektur, je Frame
    std::vector<float> noteCentres;               ///< mittlere Tonhöhe je Note nach der Korrektur
    std::set<std::size_t> selectedNotes;
    juce::String pitchProblem;                    ///< warum es keine Noten gibt
    float lowestSemitone = 48.0f;                 ///< unterer Rand der Anzeige
    float visibleSemitones = 24.0f;
    bool draggingNotes = false;
    bool notesMoved = false;
    bool pitchDirty = false;                      ///< Anzeige weicht vom gespeicherten Stand ab
    std::vector<float> dragStartShifts;
    std::array<juce::Slider, numPitchSliders> pitchSliders;
    std::array<juce::Label, numPitchSliders> pitchLabels;
    juce::TextButton resetPitchButton;
    IconButton auditionButton; ///< Vorhören an/aus (Tonhöhen-Ansicht)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleEditor)
};

} // namespace fk::ui
