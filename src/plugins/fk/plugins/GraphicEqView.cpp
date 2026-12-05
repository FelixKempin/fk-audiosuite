#include "fk/plugins/GraphicEqView.h"

#include "fk/plugins/GraphicEqProcessor.h"
#include "fk/plugins/ui/PluginTheme.h"

namespace fk::plugins
{

namespace
{
constexpr float rangeDb = 12.0f;
constexpr float labelHeight = 16.0f;
constexpr float scaleWidth = 28.0f;
} // namespace

GraphicEqView::GraphicEqView (GraphicEqProcessor& processor)
{
    auto& parameters = processor.getParameterState();

    for (std::size_t index = 0; index < processor.getBandCount(); ++index)
    {
        auto* parameter = parameters.getParameter (GraphicEqProcessor::bandParameterId (index));
        jassert (parameter != nullptr);
        auto band =
            std::make_unique<Band> (*parameter, GraphicEqProcessor::bandLabel (processor.getBandCount(), index));
        auto* raw = band.get();
        band->attachment = std::make_unique<juce::ParameterAttachment> (*parameter,
                                                                        [this, raw] (float value)
                                                                        {
                                                                            raw->gainDb = value;
                                                                            repaint();
                                                                        });
        band->attachment->sendInitialUpdate();
        bands.push_back (std::move (band));
    }

    setTooltip (TRANS ("Drag a fader, or drag across the faders to draw a curve. Double-click resets a band to 0 dB"));
}

GraphicEqView::~GraphicEqView() = default;

int GraphicEqView::getNumBands() const noexcept
{
    return static_cast<int> (bands.size());
}

float GraphicEqView::getBandGainDb (int band) const
{
    return bands[static_cast<std::size_t> (band)]->gainDb;
}

juce::Rectangle<float> GraphicEqView::faderArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (scaleWidth).withTrimmedBottom (labelHeight).reduced (0.0f, 6.0f);
}

int GraphicEqView::bandAt (float x) const
{
    const auto area = faderArea();
    const float slot = area.getWidth() / static_cast<float> (bands.size());
    return juce::jlimit (0, getNumBands() - 1, static_cast<int> ((x - area.getX()) / slot));
}

float GraphicEqView::gainAt (float y) const
{
    const auto area = faderArea();
    const float position = juce::jlimit (0.0f, 1.0f, (y - area.getY()) / area.getHeight());
    return rangeDb - position * 2.0f * rangeDb;
}

float GraphicEqView::yFor (float gainDb) const
{
    const auto area = faderArea();
    return area.getY() + (rangeDb - gainDb) / (2.0f * rangeDb) * area.getHeight();
}

void GraphicEqView::paint (juce::Graphics& g)
{
    const auto area = faderArea();
    const float slot = area.getWidth() / static_cast<float> (bands.size());
    const float zeroY = yFor (0.0f);
    g.setFont (juce::Font (juce::FontOptions (10.0f)));

    // Skala links und Rasterlinien.
    for (const float db : { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f })
    {
        const float y = yFor (db);
        g.setColour (db == 0.0f ? ui::theme::borderStrong : ui::theme::gridBeat);
        g.drawHorizontalLine (juce::roundToInt (y), area.getX(), area.getRight());
        g.setColour (ui::theme::textSecondary);
        g.drawText (juce::String (juce::roundToInt (db)),
                    juce::Rectangle<float> (0.0f, y - 7.0f, scaleWidth - 6.0f, 14.0f),
                    juce::Justification::centredRight);
    }

    for (std::size_t index = 0; index < bands.size(); ++index)
    {
        const Band& band = *bands[index];
        const float centreX = area.getX() + (static_cast<float> (index) + 0.5f) * slot;
        const float trackWidth = juce::jmin (6.0f, slot * 0.3f);
        const float y = yFor (band.gainDb);

        // Bahn, darauf der Ausschlag von der Mitte aus, darauf der Griff.
        g.setColour (ui::theme::backgroundInput);
        g.fillRoundedRectangle (
            centreX - trackWidth * 0.5f, area.getY(), trackWidth, area.getHeight(), trackWidth * 0.5f);
        g.setColour (ui::theme::accent);
        g.fillRect (juce::Rectangle<float> (
            centreX - trackWidth * 0.5f, juce::jmin (y, zeroY), trackWidth, std::abs (y - zeroY)));

        const float thumbWidth = juce::jmin (18.0f, slot - 4.0f);
        g.setColour (ui::theme::textPrimary);
        g.fillRoundedRectangle (centreX - thumbWidth * 0.5f, y - 3.0f, thumbWidth, 6.0f, 2.0f);

        g.setColour (ui::theme::textSecondary);
        // Schmale Bänder (30 Stück): die Beschriftung darf gestaucht werden, statt abzubrechen.
        g.drawFittedText (band.label,
                          juce::Rectangle<float> (
                              centreX - slot * 0.5f, static_cast<float> (getHeight()) - labelHeight, slot, labelHeight)
                              .toNearestInt(),
                          juce::Justification::centred,
                          1,
                          0.55f);
    }
}

void GraphicEqView::setFromMouse (const juce::MouseEvent& event)
{
    Band& band = *bands[static_cast<std::size_t> (bandAt (event.position.x))];
    band.attachment->setValueAsPartOfGesture (gainAt (event.position.y));
}

void GraphicEqView::mouseDown (const juce::MouseEvent& event)
{
    // Eine Geste über alle Bänder: Beim Malen einer Kurve fasst der Host alles zu einem Schritt zusammen.
    for (auto& band : bands)
        band->attachment->beginGesture();

    dragging = true;
    setFromMouse (event);
}

void GraphicEqView::mouseDrag (const juce::MouseEvent& event)
{
    if (dragging)
        setFromMouse (event);
}

void GraphicEqView::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;

    for (auto& band : bands)
        band->attachment->endGesture();
}

void GraphicEqView::mouseDoubleClick (const juce::MouseEvent& event)
{
    Band& band = *bands[static_cast<std::size_t> (bandAt (event.position.x))];
    band.attachment->setValueAsCompleteGesture (0.0f);
}

} // namespace fk::plugins
