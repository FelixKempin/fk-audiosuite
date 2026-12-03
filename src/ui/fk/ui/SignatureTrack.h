#pragma once

#include "fk/services/SignatureService.h"
#include "fk/services/TimelineService.h"
#include "fk/ui/TrackHeightHandle.h"
#include "fk/ui/TrackLane.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace fk::ui
{

/// Signaturspur zwischen Lineal und Spuren mit drei Lagen: Tempo (Punkte, Sprung oder Rampe),
/// Taktart (Wechsel am Taktanfang) und Tonart (Grundton und Skala). Klick in eine Lage setzt
/// einen Punkt am Raster, Klick auf einen Punkt bearbeitet ihn, Rechtsklick entfernt ihn
/// (Taktart, Tonart). Tempopunkte lassen sich auswählen (Klick), ziehen (waagerecht Zeit,
/// senkrecht BPM) und per Doppelklick zwischen Sprung und Rampe umschalten; der ausgewählte Punkt
/// wird mit Entf entfernt, sein Tempo mit Enter (Zahlenfeld) oder den Pfeiltasten geändert, und
/// der Rechtsklick öffnet dasselbe als Menü. Links stehen die Lagennamen in Spurkopf-Breite.
/// Die Tempolage lässt sich an der Unterkante der Signaturspur (unter den Lagennamen) höher ziehen,
/// damit Tempoverläufe genauer zu zeichnen sind; die Höhe liegt im Projekt.
class SignatureTrack final : public juce::Component,
                             public juce::SettableTooltipClient,
                             private services::SignatureService::Listener
{
public:
    static constexpr int laneHeight = 18;
    static constexpr int numLanes = 3;
    static constexpr int totalHeight = laneHeight * numLanes; ///< mit der kleinsten Tempolage

    /// Die Höhe der Tempolage hat sich geändert (Ziehen, Projektwechsel): Das Arrangement ordnet neu.
    std::function<void()> onHeightChanged;

    /// Höhe, die die Signaturspur gerade braucht: Tempolage aus dem Projekt plus Taktart und Tonart.
    [[nodiscard]] int getPreferredHeight() const;

    /// Höhe der Tempolage setzen (Ziehen am Griff; der Service begrenzt).
    void setTempoLaneHeight (int height);

    /// Eine Aktion wurde abgelehnt (zum Beispiel: der erste Tempopunkt bleibt); Text für den Benutzer.
    std::function<void (const juce::String& message)> onError;

    SignatureTrack (services::SignatureService& signatureService, services::TimelineService& timelineService);
    ~SignatureTrack() override;

    void setSettings (LaneSettings newSettings);

    /// Ausgewählter Tempopunkt (Index in der Liste des Service) oder -1.
    [[nodiscard]] int getSelectedTempoPoint() const noexcept { return selectedTempoPoint; }
    void selectTempoPoint (int index);

    /// Entfernt den ausgewählten Tempopunkt (Entf, Menü). Der erste bleibt; das meldet onError.
    void removeSelectedTempoPoint();

    /// Setzt das Tempo des ausgewählten Punkts (Zahlenfeld, Pfeiltasten); Sprung oder Rampe bleibt.
    void setSelectedTempo (double bpm);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    enum class Lane
    {
        tempo = 0,
        timeSignature = 1,
        key = 2
    };

    struct TempoDrag
    {
        int index = -1;
        double bpm = 120.0;
        double seconds = 0.0;
        bool moved = false;
    };

    void signatureChanged() override;
    void refresh();

    [[nodiscard]] Lane laneAt (int y) const;
    [[nodiscard]] juce::Rectangle<int> laneArea (Lane lane) const;
    [[nodiscard]] int xForSeconds (double seconds) const;
    [[nodiscard]] double secondsForX (int x, bool snap) const;
    [[nodiscard]] float yForBpm (double bpm) const;
    [[nodiscard]] double bpmForY (float y) const;
    [[nodiscard]] int findTempoPointAt (juce::Point<int> position) const;
    [[nodiscard]] int findMarkerAt (Lane lane, int x) const;

    void paintTempoLane (juce::Graphics& g);
    void paintMarkerLane (juce::Graphics& g, Lane lane);
    void showTempoMenu (juce::Point<int> screenPosition);
    void showTempoEditor();
    void toggleRamp (int index);
    [[nodiscard]] int findTempoPointNear (double seconds) const;
    void showTimeSignatureMenu (juce::Point<int> screenPosition, double seconds, int existingIndex);
    void showKeyChooser (juce::Rectangle<int> screenArea, double seconds, int existingIndex);
    void reportError (const core::Error& error) const;

    services::SignatureService& signature;
    services::TimelineService& timeline;
    LaneSettings settings;
    std::vector<services::TempoPointInfo> tempoPoints;
    std::vector<services::TimeSignaturePointInfo> timeSignaturePoints;
    std::vector<services::KeyPointInfo> keyPoints;
    std::optional<TempoDrag> tempoDrag;
    int selectedTempoPoint = -1;
    TrackHeightHandle heightHandle;
    int tempoLaneHeight = laneHeight;
    int tempoLaneHeightAtDragStart = laneHeight;
    double minBpm = 40.0;
    double maxBpm = 200.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SignatureTrack)
};

} // namespace fk::ui
