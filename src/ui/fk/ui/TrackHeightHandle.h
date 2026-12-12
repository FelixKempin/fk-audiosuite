#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace fk::ui
{

/// Griff an der Unterkante einer Zeile in der Spurliste: Ziehen ändert ihre Höhe, Doppelklick
/// setzt sie zurück. Unsichtbar, bis die Maus darüber ist; der Zeiger zeigt den Doppelpfeil.
class TrackHeightHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int thickness = 6;

    std::function<void()> onDragStarted;

    /// Abstand in Pixeln seit Beginn des Ziehens (positiv = nach unten = höher).
    std::function<void (int distanceY)> onDragged;
    std::function<void()> onReset;

    explicit TrackHeightHandle (const juce::String& tooltip);

    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;
};

} // namespace fk::ui
