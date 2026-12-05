#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

namespace fk::plugins
{

class GraphicEqProcessor;

/// Fader-Feld des grafischen EQ: je Band ein senkrechter Schieber von −12 bis +12 dB, darunter
/// die Frequenz. Ziehen quer über das Feld "malt" eine Kurve: Jedes überstrichene Band nimmt die
/// Höhe der Maus an. Doppelklick setzt ein Band auf 0 dB. Jeder Schieber bindet über
/// juce::ParameterAttachment an seinen Parameter und hält keinen eigenen Wert.
class GraphicEqView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GraphicEqView (GraphicEqProcessor& processor);
    ~GraphicEqView() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;

    [[nodiscard]] int getNumBands() const noexcept;
    [[nodiscard]] float getBandGainDb (int band) const;

private:
    struct Band
    {
        juce::RangedAudioParameter& parameter;
        juce::String label;
        float gainDb = 0.0f;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

    [[nodiscard]] juce::Rectangle<float> faderArea() const;
    [[nodiscard]] int bandAt (float x) const;
    [[nodiscard]] float gainAt (float y) const;
    [[nodiscard]] float yFor (float gainDb) const;
    void setFromMouse (const juce::MouseEvent& event);

    std::vector<std::unique_ptr<Band>> bands;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE (GraphicEqView)
};

} // namespace fk::plugins
