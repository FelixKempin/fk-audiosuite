#pragma once

#include "fk/plugins/ui/SpectrumView.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace fk::plugins
{

class MultibandCompressorProcessor;

/// Szene des Multiband-Kompressors: Spektrum des Ausgangssignals, darüber die vier Bänder als
/// farbige Felder. Die Trennlinien lassen sich seitlich ziehen, die Schwelle jedes Bandes ist
/// eine waagerechte Linie zum Hoch- und Herunterziehen, und von oben hängt je Band ein Balken,
/// der die aktuelle Absenkung zeigt. Klick auf den Bandnamen schaltet Solo, Doppelklick Bypass.
class MultibandView final : public juce::Component, private juce::Timer
{
public:
    explicit MultibandView (MultibandCompressorProcessor& processor);

    void resized() override;
    void paintOverChildren (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;

private:
    static constexpr std::size_t numBands = 4;

    /// Was unter der Maus liegt.
    struct Target
    {
        enum class Kind
        {
            none,
            crossover,
            threshold,
            name
        };
        Kind kind = Kind::none;
        std::size_t index = 0;
    };

    void timerCallback() override;
    [[nodiscard]] Target targetAt (juce::Point<float> position) const;
    [[nodiscard]] juce::Rectangle<float> bandArea (std::size_t band) const;
    [[nodiscard]] float valueOf (juce::RangedAudioParameter* parameter) const;
    static void setValue (juce::RangedAudioParameter* parameter, float value);

    MultibandCompressorProcessor& processor;
    ui::SpectrumView spectrum;
    std::array<juce::RangedAudioParameter*, numBands - 1> crossovers {};
    std::array<juce::RangedAudioParameter*, numBands> thresholds {};
    std::array<juce::RangedAudioParameter*, numBands> solos {};
    std::array<juce::RangedAudioParameter*, numBands> bypasses {};
    std::array<float, numBands> shownReduction {}; ///< geglättet für die Anzeige
    Target dragged;
};

} // namespace fk::plugins
