#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace fk::plugins
{

class TunerProcessor;

/// Anzeige des Stimmgeräts: groß der Notenname, darunter ein Zeiger über einer Skala von −50 bis
/// +50 Cent (grün, wenn innerhalb von ±3 Cent) und die Frequenz. Fragt den Prozessor 30-mal pro
/// Sekunde; der Zeiger gleitet, damit er nicht zittert.
class TunerView final : public juce::Component, private juce::Timer
{
public:
    explicit TunerView (TunerProcessor& processor);

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    TunerProcessor& processor;
    juce::String noteName;
    float shownCents = 0.0f;
    float frequencyHz = 0.0f;
    bool hasNote = false;
};

} // namespace fk::plugins
