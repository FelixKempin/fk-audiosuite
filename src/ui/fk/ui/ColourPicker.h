#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

namespace fk::ui
{

/// Freie Farbwahl für Spuren und Ordner: Farbfeld mit Reglern und Hex-Wert. Erst "Apply" übernimmt
/// die Farbe, damit die Wahl ein Undo-Schritt ist und nicht einer je Mausbewegung.
class ColourPicker final : public juce::Component
{
public:
    ColourPicker (juce::Colour initial, std::function<void (juce::Colour)> onApplied);

    [[nodiscard]] juce::Colour getCurrentColour() const;
    void setCurrentColour (juce::Colour colour);

    /// Übernimmt die gewählte Farbe (deckend) und schließt die Sprechblase, in der die Wahl sitzt.
    void apply();

    void resized() override;

    /// Öffnet die Farbwahl als Sprechblase an der Bildschirmfläche (Spurkopf).
    static void
    show (juce::Rectangle<int> screenArea, juce::Colour initial, std::function<void (juce::Colour)> onApplied);

private:
    std::function<void (juce::Colour)> applied;
    juce::ColourSelector selector { juce::ColourSelector::showColourAtTop | juce::ColourSelector::editableColour |
                                    juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace };
    juce::TextButton applyButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColourPicker)
};

} // namespace fk::ui
