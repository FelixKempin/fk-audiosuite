#pragma once

#include "fk/plugins/ui/BandHandles.h"
#include "fk/plugins/ui/CurveView.h"
#include "fk/plugins/ui/SpectrumView.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

namespace fk::plugins::ui
{

/// Spektrum, darüber eine Kurve (Frequenzgang) und ziehbare Griffe: die Szene des FK EQ als
/// allgemeiner Baustein für andere Plugins (Dynamic EQ, Channel Strip). Die Kurve wird laufend
/// neu gezeichnet, damit auch bewegte Anteile (dynamische Absenkung) sichtbar sind.
class SpectrumCurveView final : public juce::Component, private juce::Timer
{
public:
    struct Handle
    {
        juce::RangedAudioParameter* frequency = nullptr;
        juce::RangedAudioParameter* gain = nullptr; ///< senkrecht ziehen; nullptr = nur Frequenz
        juce::RangedAudioParameter* q = nullptr;    ///< Mausrad; nullptr = keine Güte
        juce::Colour colour;
        juce::String label;
    };

    SpectrumCurveView (analysis::SpectrumAnalyser& analyser,
                       std::function<float (float hz)> responseDb,
                       const std::vector<Handle>& handleList);
    ~SpectrumCurveView() override;

    void resized() override;

private:
    void timerCallback() override;

    SpectrumView spectrum;
    CurveView curve;
    BandHandles handles;
};

/// Betrag einfacher Filter in dB, für gezeichnete Frequenzgänge (analoge Näherung).
[[nodiscard]] float bellDb (float hz, float centreHz, float gainDb, float q) noexcept;
[[nodiscard]] float lowShelfDb (float hz, float cornerHz, float gainDb) noexcept;
[[nodiscard]] float highShelfDb (float hz, float cornerHz, float gainDb) noexcept;
[[nodiscard]] float highPassDb (float hz, float cutoffHz) noexcept; ///< 12 dB je Oktave

} // namespace fk::plugins::ui
