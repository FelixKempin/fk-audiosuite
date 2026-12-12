#include "fk/ui/TrackHeightHandle.h"

#include "fk/ui/Theme.h"

namespace fk::ui
{

TrackHeightHandle::TrackHeightHandle (const juce::String& tooltip)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setTooltip (tooltip);
}

void TrackHeightHandle::paint (juce::Graphics& g)
{
    if (! isMouseOverOrDragging())
        return;

    g.setColour (theme::accent);
    g.fillRect (getLocalBounds().withSizeKeepingCentre (getWidth(), 2));
}

void TrackHeightHandle::mouseEnter (const juce::MouseEvent&)
{
    repaint();
}

void TrackHeightHandle::mouseExit (const juce::MouseEvent&)
{
    repaint();
}

void TrackHeightHandle::mouseDown (const juce::MouseEvent&)
{
    if (onDragStarted)
        onDragStarted();
}

void TrackHeightHandle::mouseDrag (const juce::MouseEvent& event)
{
    if (onDragged)
        onDragged (event.getDistanceFromDragStartY());
}

void TrackHeightHandle::mouseUp (const juce::MouseEvent&)
{
    repaint();
}

void TrackHeightHandle::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onReset)
        onReset();
}

} // namespace fk::ui
