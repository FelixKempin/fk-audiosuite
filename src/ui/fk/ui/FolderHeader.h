#pragma once

#include "fk/services/TrackService.h"
#include "fk/ui/IconButton.h"
#include "fk/ui/TimeMapping.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace fk::ui
{

/// Kopf einer Ordnerspur: Auf-/Zuklappen, Name, Mute/Solo für den ganzen Inhalt. Ziehen am Namen
/// verschiebt den Ordner samt Inhalt, Rechtsklick: Umbenennen, Farbe, Auflösen, mit Inhalt löschen.
class FolderHeader final : public juce::Component
{
public:
    FolderHeader (services::TrackService& trackService, services::FolderHandle& folder);
    ~FolderHeader() override;

    /// Wie beim Spurkopf: Zeiger bewegt und losgelassen (Bildschirm-y).
    std::function<void (int screenY)> onReorderDrag;
    std::function<void (int screenY)> onReorderDrop;
    std::function<void (const juce::String& message)> onError;

    /// Kontextmenü: alle Effekte aller Spuren im Ordner (auch in Unterordnern) umgehen oder einschalten.
    std::function<void (bool enabled)> onEffectsEnabledRequested;

    /// Button mit Klaviatur: alle MIDI-Spuren des Ordners als Layer im Key Editor öffnen.
    std::function<void()> onEditMidiRequested;

    void refresh();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;

private:
    void showContextMenu();
    [[nodiscard]] bool isDragHandle (const juce::MouseEvent& event) const;

    services::TrackService& tracks;
    services::FolderHandle& folder; // Handle: gehört dem Edit; das Arrangement baut bei Änderungen neu
    services::FolderInfo info;
    bool reordering = false;

    IconButton collapseButton;
    IconButton editMidiButton;
    juce::Label nameLabel;
    juce::TextButton muteButton;
    juce::TextButton soloButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FolderHeader)
};

/// Zeitachse einer Ordnerspur: zeigt auch zugeklappt, was im Ordner steckt. MIDI-Spuren liegen
/// übereinander in einem Band, jede Note in der Farbe ihrer Spur (Tonhöhe = Höhe im Band). Audiospuren
/// stehen darunter als schmale Zeilen untereinander, je Clip ein Block. Hat der Ordner nur eine der
/// beiden Arten, bekommt sie die ganze Höhe.
class FolderLane final : public juce::Component
{
public:
    FolderLane (services::TrackService& trackService, services::FolderHandle& folder);

    void setMapping (TimeMapping newMapping);
    void refresh();
    void paint (juce::Graphics& g) override;

private:
    struct Block
    {
        double start = 0.0;
        double end = 0.0;
        juce::Colour colour;
    };

    /// Eine Note im MIDI-Band.
    struct Note
    {
        double start = 0.0;
        double end = 0.0;
        int pitch = 60;
        juce::Colour colour;
    };

    void paintMidiBand (juce::Graphics& g, juce::Rectangle<float> area) const;
    void paintAudioRows (juce::Graphics& g, juce::Rectangle<float> area) const;

    services::TrackService& tracks;
    services::FolderHandle& folder;
    std::vector<Block> midiClips;              ///< Ausdehnung der MIDI-Clips, als blasse Fläche hinter den Noten
    std::vector<Note> notes;                   ///< Noten aller MIDI-Spuren im Ordner
    std::vector<std::vector<Block>> audioRows; ///< je Audiospur mit Clips eine Zeile
    int lowestPitch = 127;
    int highestPitch = 0;
    juce::Colour folderColour;
    TimeMapping mapping;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FolderLane)
};

} // namespace fk::ui
