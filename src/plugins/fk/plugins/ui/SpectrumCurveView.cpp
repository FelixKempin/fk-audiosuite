#include "fk/plugins/ui/SpectrumCurveView.h"

#include <cmath>

namespace fk::plugins::ui
{

SpectrumCurveView::SpectrumCurveView (analysis::SpectrumAnalyser& analyser,
                                      std::function<float (float hz)> responseDb,
                                      const std::vector<Handle>& handleList)
    : spectrum (analyser)
    , curve (std::move (responseDb))
{
    spectrum.setDecibelRange (-24.0f, 24.0f);
    addAndMakeVisible (spectrum);
    addAndMakeVisible (curve);
    addAndMakeVisible (handles);

    for (const auto& handle : handleList)
        if (handle.frequency != nullptr)
            handles.addHandle (*handle.frequency, handle.gain, handle.q, handle.colour, handle.label);

    handles.onChanged = [this] { curve.refresh(); };
    startTimerHz (20);
}

SpectrumCurveView::~SpectrumCurveView()
{
    stopTimer();
}

void SpectrumCurveView::resized()
{
    const auto area = getLocalBounds();
    spectrum.setBounds (area);
    curve.setBounds (area);
    handles.setBounds (area);
    curve.setScale (spectrum.getScale());
    handles.setScale (spectrum.getScale());
}

void SpectrumCurveView::timerCallback()
{
    curve.refresh();
}

float bellDb (float hz, float centreHz, float gainDb, float q) noexcept
{
    if (gainDb == 0.0f)
        return 0.0f;

    // Glockenfilter: (s² + s·A/Q + 1) / (s² + s/(A·Q) + 1), A = 10^(dB/40).
    const float a = std::pow (10.0f, gainDb / 40.0f);
    const float w = hz / centreHz;
    const float common = (1.0f - w * w) * (1.0f - w * w);
    const float numerator = common + (w * a / q) * (w * a / q);
    const float denominator = common + (w / (a * q)) * (w / (a * q));
    return 10.0f * std::log10 (numerator / juce::jmax (1.0e-12f, denominator));
}

float lowShelfDb (float hz, float cornerHz, float gainDb) noexcept
{
    // Erste Ordnung: (s + g·w0) / (s + w0): unten g, oben 1.
    const float g = std::pow (10.0f, gainDb / 20.0f);
    const float w = hz / cornerHz;
    return 10.0f * std::log10 ((w * w + g * g) / (w * w + 1.0f));
}

float highShelfDb (float hz, float cornerHz, float gainDb) noexcept
{
    const float g = std::pow (10.0f, gainDb / 20.0f);
    const float w = hz / cornerHz;
    return 10.0f * std::log10 ((g * g * w * w + 1.0f) / (w * w + 1.0f));
}

float highPassDb (float hz, float cutoffHz) noexcept
{
    const float w = hz / cutoffHz;
    const float w4 = w * w * w * w;
    return 10.0f * std::log10 (juce::jmax (1.0e-12f, w4 / (1.0f + w4)));
}

} // namespace fk::plugins::ui
