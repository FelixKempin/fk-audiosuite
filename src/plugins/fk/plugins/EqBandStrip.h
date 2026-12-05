#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

namespace fk::plugins
{

class EqProcessor;

/// Reglerleiste des EQ: oben acht Tasten für die Bänder, darunter die Regler des gewählten Bandes
/// (Ein, Typ, Frequenz, Gain, Q, Stereo/Mitte/Seite). So bleiben acht Bänder auf einer Zeile
/// bedienbar. Das gewählte Band steht in EqProcessor::getSelectedBand(); ein Klick auf einen Griff
/// über dem Spektrum wählt dasselbe Band.
class EqBandStrip final : public juce::Component, private juce::Value::Listener
{
public:
    static const int preferredHeight;

    explicit EqBandStrip (EqProcessor& processor);
    ~EqBandStrip() override;

    void resized() override;

    [[nodiscard]] int getSelectedBand() const;

private:
    void valueChanged (juce::Value& value) override;
    void showBand (int band);

    EqProcessor& processor;
    juce::Value selectedBand;
    std::vector<std::unique_ptr<juce::TextButton>> bandButtons;
    std::vector<std::unique_ptr<juce::Component>> controls;

    JUCE_DECLARE_NON_COPYABLE (EqBandStrip)
};

} // namespace fk::plugins
