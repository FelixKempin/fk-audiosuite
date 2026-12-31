#include "fk/ui/SignatureTrack.h"

#include "fk/services/ErrorText.h"
#include "fk/ui/Theme.h"

#include <cmath>

namespace fk::ui
{

namespace
{
constexpr float pointRadius = 4.0f;
constexpr float selectionRingRadius = 6.5f;
constexpr int markerHitWidth = 60;

const std::vector<services::TimeSignature>& commonSignatures()
{
    static const std::vector<services::TimeSignature> signatures { { 4, 4 }, { 3, 4 }, { 2, 4 },  { 6, 8 },
                                                                   { 5, 4 }, { 7, 8 }, { 12, 8 }, { 9, 8 } };
    return signatures;
}

/// Inhalt der Sprechblase zur Tonartwahl: Grundton und Skala, Änderung wirkt sofort.
class KeyChooser final : public juce::Component
{
public:
    KeyChooser (int rootNote, services::ScaleKind scale, std::function<void (int, services::ScaleKind)> onChanged)
        : apply (std::move (onChanged))
    {
        for (int note = 0; note < 12; ++note)
            rootBox.addItem (services::SignatureService::getNoteName (note), note + 1);

        for (int i = 0; i <= static_cast<int> (services::ScaleKind::melodicMinor); ++i)
            scaleBox.addItem (services::SignatureService::getScaleName (static_cast<services::ScaleKind> (i)), i + 1);

        rootBox.setSelectedId (rootNote + 1, juce::dontSendNotification);
        scaleBox.setSelectedId (static_cast<int> (scale) + 1, juce::dontSendNotification);
        rootBox.setTooltip (TRANS ("Root note"));
        scaleBox.setTooltip (TRANS ("Scale"));
        rootBox.onChange = [this] { changed(); };
        scaleBox.onChange = [this] { changed(); };
        addAndMakeVisible (rootBox);
        addAndMakeVisible (scaleBox);
        setSize (260, 32);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (theme::spacingSmall);
        rootBox.setBounds (area.removeFromLeft (70));
        area.removeFromLeft (theme::spacingSmall);
        scaleBox.setBounds (area);
    }

private:
    void changed()
    {
        if (apply)
            apply (rootBox.getSelectedId() - 1, static_cast<services::ScaleKind> (scaleBox.getSelectedId() - 1));
    }

    std::function<void (int, services::ScaleKind)> apply;
    juce::ComboBox rootBox;
    juce::ComboBox scaleBox;
};

/// Inhalt der Sprechblase zum Tempo eines Punkts: Zahlenfeld in BPM, Enter übernimmt.
class TempoEditor final : public juce::Component
{
public:
    TempoEditor (double bpm, std::function<void (double)> onChanged)
        : apply (std::move (onChanged))
    {
        label.setText ("BPM", juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, theme::textSecondary);
        field.setText (juce::String (bpm, 2), juce::dontSendNotification);
        field.setSelectAllWhenFocused (true);
        field.setInputRestrictions (8, "0123456789.,");
        field.setTooltip (TRANS ("Tempo of this point in BPM; Enter applies"));
        field.onReturnKey = [this] { changed(); };
        addAndMakeVisible (label);
        addAndMakeVisible (field);
        setSize (150, 32);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (theme::spacingSmall);
        label.setBounds (area.removeFromLeft (40));
        field.setBounds (area);
    }

    void visibilityChanged() override
    {
        if (isShowing())
            field.grabKeyboardFocus();
    }

private:
    void changed()
    {
        // Komma wie Punkt lesen (deutsche Tastatur); Unsinn und 0 ändern nichts.
        const auto bpm = field.getText().replaceCharacter (',', '.').getDoubleValue();

        if (apply && bpm > 0.0)
            apply (bpm);
    }

    std::function<void (double)> apply;
    juce::Label label;
    juce::TextEditor field;
};
} // namespace

SignatureTrack::SignatureTrack (services::SignatureService& signatureService,
                                services::TimelineService& timelineService)
    : signature (signatureService)
    , timeline (timelineService)
    , heightHandle (TRANS ("Drag: make the tempo lane taller or lower, double-click: default height"))
{
    heightHandle.setComponentID ("signatureHeightHandle"); // für Tests
    heightHandle.onDragStarted = [this] { tempoLaneHeightAtDragStart = tempoLaneHeight; };
    heightHandle.onDragged = [this] (int distanceY) { setTempoLaneHeight (tempoLaneHeightAtDragStart + distanceY); };
    heightHandle.onReset = [this] { setTempoLaneHeight (services::SignatureService::minTempoLaneHeight); };
    addAndMakeVisible (heightHandle);

    setTooltip (
        TRANS ("Signature track: click sets tempo, time signature or key on the grid. Tempo point: click selects (Del removes, Enter or arrow keys change the tempo), drag (time/BPM), double-click jump/ramp, right-click: menu"));
    setWantsKeyboardFocus (true); // der Klick holt den Fokus: Entf, Enter und Pfeiltasten gelten dem ausgewählten Punkt
    signature.addListener (*this);
    refresh();
}

SignatureTrack::~SignatureTrack()
{
    signature.removeListener (*this);
}

void SignatureTrack::setSettings (LaneSettings newSettings)
{
    settings = newSettings;
    repaint();
}

void SignatureTrack::signatureChanged()
{
    refresh();
}

int SignatureTrack::getPreferredHeight() const
{
    return tempoLaneHeight + laneHeight * (numLanes - 1);
}

void SignatureTrack::setTempoLaneHeight (int height)
{
    signature.setTempoLaneHeight (height);
    const int stored = signature.getTempoLaneHeight();

    if (stored == tempoLaneHeight)
        return;

    tempoLaneHeight = stored;

    if (onHeightChanged)
        onHeightChanged();

    resized(); // Griff an die neue Unterkante der Tempolage
    repaint();
}

void SignatureTrack::resized()
{
    // Griff an der Unterkante der Tempolage, nur unter ihrem Namen: Dort sucht man ihn, und rechts davon
    // gehört die Fläche den Tempopunkten.
    heightHandle.setBounds (
        0, tempoLaneHeight - TrackHeightHandle::thickness, theme::trackHeaderWidth, TrackHeightHandle::thickness);
}

void SignatureTrack::refresh()
{
    // Anderes Projekt, andere Höhe der Tempolage.
    if (const int stored = signature.getTempoLaneHeight(); stored != tempoLaneHeight)
    {
        tempoLaneHeight = stored;

        if (onHeightChanged)
            onHeightChanged();

        resized();
    }

    tempoPoints = signature.getTempoPoints();
    timeSignaturePoints = signature.getTimeSignaturePoints();
    keyPoints = signature.getKeyPoints();

    // BPM-Skala der Tempolage: alle Punkte sichtbar, mit Rand, mindestens 40..200.
    minBpm = 40.0;
    maxBpm = 200.0;

    for (const auto& point : tempoPoints)
    {
        minBpm = juce::jmin (minBpm, point.bpm - 20.0);
        maxBpm = juce::jmax (maxBpm, point.bpm + 20.0);
    }

    // Nach Undo oder Entfernen kann der gemerkte Index ins Leere zeigen.
    if (selectedTempoPoint >= static_cast<int> (tempoPoints.size()))
        selectedTempoPoint = -1;

    repaint();
}

void SignatureTrack::selectTempoPoint (int index)
{
    const int valid = index >= 0 && index < static_cast<int> (tempoPoints.size()) ? index : -1;

    if (valid == selectedTempoPoint)
        return;

    selectedTempoPoint = valid;
    repaint();
}

void SignatureTrack::removeSelectedTempoPoint()
{
    if (selectedTempoPoint < 0)
        return;

    const auto result = signature.removeTempoPoint (selectedTempoPoint);

    if (! result)
    {
        reportError (result.error());
        return;
    }

    selectedTempoPoint = -1;
    refresh();
}

void SignatureTrack::setSelectedTempo (double bpm)
{
    if (selectedTempoPoint < 0 || selectedTempoPoint >= static_cast<int> (tempoPoints.size()))
        return;

    const bool ramp = tempoPoints[static_cast<std::size_t> (selectedTempoPoint)].ramp;

    if (const auto result = signature.setTempoPoint (selectedTempoPoint, bpm, ramp); ! result)
        reportError (result.error());

    refresh();
}

void SignatureTrack::toggleRamp (int index)
{
    if (index < 0 || index >= static_cast<int> (tempoPoints.size()))
        return;

    const auto& point = tempoPoints[static_cast<std::size_t> (index)];

    if (const auto result = signature.setTempoPoint (index, point.bpm, ! point.ramp); ! result)
        reportError (result.error());
}

int SignatureTrack::findTempoPointNear (double seconds) const
{
    int nearest = -1;
    double smallestDistance = 0.0;

    for (int i = 0; i < static_cast<int> (tempoPoints.size()); ++i)
    {
        const auto distance = std::abs (tempoPoints[static_cast<std::size_t> (i)].seconds - seconds);

        if (nearest < 0 || distance < smallestDistance)
        {
            nearest = i;
            smallestDistance = distance;
        }
    }

    return nearest;
}

SignatureTrack::Lane SignatureTrack::laneAt (int y) const
{
    if (y < tempoLaneHeight)
        return Lane::tempo;

    return y < tempoLaneHeight + laneHeight ? Lane::timeSignature : Lane::key;
}

juce::Rectangle<int> SignatureTrack::laneArea (Lane lane) const
{
    // Die Tempolage ist die oberste und als einzige in der Höhe veränderlich.
    const int width = getWidth() - theme::trackHeaderWidth;

    if (lane == Lane::tempo)
        return { theme::trackHeaderWidth, 0, width, tempoLaneHeight };

    return { theme::trackHeaderWidth, tempoLaneHeight + (static_cast<int> (lane) - 1) * laneHeight, width, laneHeight };
}

int SignatureTrack::xForSeconds (double seconds) const
{
    return theme::trackHeaderWidth + settings.mapping.secondsToX (seconds);
}

double SignatureTrack::secondsForX (int x, bool snap) const
{
    const auto seconds = juce::jmax (0.0, settings.mapping.xToSeconds (x - theme::trackHeaderWidth));
    return snap && settings.snapEnabled ? timeline.snapSeconds (seconds, settings.gridResolution) : seconds;
}

float SignatureTrack::yForBpm (double bpm) const
{
    const auto area = laneArea (Lane::tempo).toFloat().reduced (0.0f, pointRadius);
    const auto proportion = (bpm - minBpm) / (maxBpm - minBpm);
    return area.getBottom() - static_cast<float> (proportion) * area.getHeight();
}

double SignatureTrack::bpmForY (float y) const
{
    const auto area = laneArea (Lane::tempo).toFloat().reduced (0.0f, pointRadius);
    const auto proportion = juce::jlimit (0.0f, 1.0f, (area.getBottom() - y) / area.getHeight());
    return minBpm + proportion * (maxBpm - minBpm);
}

int SignatureTrack::findTempoPointAt (juce::Point<int> position) const
{
    for (int i = static_cast<int> (tempoPoints.size()) - 1; i >= 0; --i)
    {
        const auto& point = tempoPoints[static_cast<std::size_t> (i)];
        const juce::Point<float> centre (static_cast<float> (xForSeconds (point.seconds)), yForBpm (point.bpm));

        if (centre.getDistanceFrom (position.toFloat()) <= pointRadius * 2.0f)
            return i;
    }

    return -1;
}

int SignatureTrack::findMarkerAt (Lane lane, int x) const
{
    if (lane == Lane::timeSignature)
    {
        for (int i = static_cast<int> (timeSignaturePoints.size()) - 1; i >= 0; --i)
        {
            const int markerX = xForSeconds (timeSignaturePoints[static_cast<std::size_t> (i)].seconds);

            if (x >= markerX && x < markerX + markerHitWidth)
                return i;
        }
    }
    else if (lane == Lane::key)
    {
        for (int i = static_cast<int> (keyPoints.size()) - 1; i >= 0; --i)
        {
            const int markerX = xForSeconds (keyPoints[static_cast<std::size_t> (i)].seconds);

            if (x >= markerX && x < markerX + markerHitWidth)
                return i;
        }
    }

    return -1;
}

void SignatureTrack::paint (juce::Graphics& g)
{
    g.fillAll (theme::backgroundPanel);

    // Lagennamen links, Lagenhintergrund rechts.
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    const char* const names[numLanes] = { NEEDS_TRANS ("Tempo"), NEEDS_TRANS ("Time signature"), NEEDS_TRANS ("Key") };

    for (int i = 0; i < numLanes; ++i)
    {
        const auto lane = static_cast<Lane> (i);
        g.setColour (i % 2 == 0 ? theme::backgroundInput : theme::backgroundBase);
        g.fillRect (laneArea (lane));
        g.setColour (theme::textSecondary);
        g.drawText (juce::translate (names[i]),
                    juce::Rectangle<int> (theme::spacingMedium + theme::spacingSmall,
                                          laneArea (lane).getY(),
                                          theme::trackHeaderWidth,
                                          laneArea (lane).getHeight()),
                    juce::Justification::centredLeft);
    }

    paintTempoLane (g);
    paintMarkerLane (g, Lane::timeSignature);
    paintMarkerLane (g, Lane::key);

    g.setColour (theme::borderSubtle);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, static_cast<float> (getWidth()));
    g.drawVerticalLine (theme::trackHeaderWidth - 1, 0.0f, static_cast<float> (getHeight()));
}

void SignatureTrack::paintTempoLane (juce::Graphics& g)
{
    const auto area = laneArea (Lane::tempo);

    if (tempoPoints.empty())
        return;

    // Verlauf aus dem Service je Pixelspalte: Rampen erscheinen als Linie, Sprünge als Stufe.
    juce::Path curve;

    for (int x = area.getX(); x < area.getRight(); ++x)
    {
        const auto y = yForBpm (signature.getTempoAt (secondsForX (x, false)));

        if (x == area.getX())
            curve.startNewSubPath (static_cast<float> (x), y);
        else
            curve.lineTo (static_cast<float> (x), y);
    }

    g.setColour (theme::solo.withAlpha (0.9f));
    g.strokePath (curve, juce::PathStrokeType (1.5f));
    g.setFont (juce::Font (juce::FontOptions (10.0f)));

    for (std::size_t i = 0; i < tempoPoints.size(); ++i)
    {
        auto point = tempoPoints[i];

        if (tempoDrag && tempoDrag->index == static_cast<int> (i))
        {
            point.bpm = tempoDrag->bpm;
            point.seconds = tempoDrag->seconds;
        }

        const auto centre = juce::Point<float> (static_cast<float> (xForSeconds (point.seconds)), yForBpm (point.bpm));

        if (centre.x < static_cast<float> (area.getX()) - pointRadius)
            continue;

        g.setColour (point.ramp ? theme::accent : theme::solo);
        g.fillEllipse (juce::Rectangle<float> (pointRadius * 2.0f, pointRadius * 2.0f).withCentre (centre));

        // Ausgewählter Punkt: heller Ring, wie der Rahmen ausgewählter Clips; der Wert rückt neben den Ring.
        const bool isSelected = selectedTempoPoint == static_cast<int> (i);

        if (isSelected)
        {
            g.setColour (theme::textPrimary);
            g.drawEllipse (
                juce::Rectangle<float> (selectionRingRadius * 2.0f, selectionRingRadius * 2.0f).withCentre (centre), 1.5f);
        }

        g.setColour (theme::textPrimary);
        g.drawText (juce::String (point.bpm, 1) + (point.ramp ? " /" : ""),
                    juce::Rectangle<float> (centre.x + (isSelected ? selectionRingRadius : pointRadius) + 2.0f,
                                            tempoLaneHeight > laneHeight ? centre.y - static_cast<float> (laneHeight) * 0.5f
                                                                         : static_cast<float> (area.getY()),
                                            60.0f,
                                            static_cast<float> (laneHeight)),
                    juce::Justification::centredLeft);
    }
}

void SignatureTrack::paintMarkerLane (juce::Graphics& g, Lane lane)
{
    const auto area = laneArea (lane);
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));

    auto drawMarker = [&] (double seconds, const juce::String& text)
    {
        const int x = xForSeconds (seconds);

        if (x < area.getX() - markerHitWidth || x > area.getRight())
            return;

        g.setColour (lane == Lane::key ? theme::meterLow : theme::accent);
        g.fillRect (x, area.getY() + 2, 2, laneHeight - 4);
        g.setColour (theme::textPrimary);
        g.drawText (text, x + 5, area.getY(), markerHitWidth, laneHeight, juce::Justification::centredLeft);
    };

    if (lane == Lane::timeSignature)
        for (const auto& point : timeSignaturePoints)
            drawMarker (point.seconds,
                        juce::String (point.signature.numerator) + "/" + juce::String (point.signature.denominator));
    else
        for (const auto& point : keyPoints)
            drawMarker (point.seconds, point.name);
}

void SignatureTrack::mouseDown (const juce::MouseEvent& event)
{
    if (event.x < theme::trackHeaderWidth)
        return;

    const auto lane = laneAt (event.y);

    if (lane == Lane::tempo)
    {
        const int hit = findTempoPointAt (event.getPosition());

        if (event.mods.isPopupMenu())
        {
            // Rechtsklick wählt den Punkt und bietet an, was die Tasten auch können.
            if (hit >= 0)
            {
                selectTempoPoint (hit);
                showTempoMenu (event.getScreenPosition());
            }

            return;
        }

        if (hit >= 0)
        {
            selectTempoPoint (hit);
            const auto& point = tempoPoints[static_cast<std::size_t> (hit)];
            tempoDrag = TempoDrag { hit, point.bpm, point.seconds, false };
            return;
        }

        const auto seconds = secondsForX (event.x, true);
        const auto inserted = signature.insertTempoPoint (seconds, signature.getTempoAt (seconds), false);

        if (! inserted)
        {
            reportError (inserted.error());
            return;
        }

        // Der neue Punkt ist sofort ausgewählt (CODING_GUIDELINES.md §10a).
        refresh();
        selectTempoPoint (*inserted);
        return;
    }

    selectTempoPoint (-1);

    const int hit = findMarkerAt (lane, event.x);
    const auto seconds = secondsForX (event.x, true);

    if (event.mods.isPopupMenu())
    {
        if (hit > 0)
        {
            const auto result =
                lane == Lane::timeSignature ? signature.removeTimeSignature (hit) : signature.removeKey (hit);

            if (! result)
                reportError (result.error());
        }

        return;
    }

    if (lane == Lane::timeSignature)
        showTimeSignatureMenu (event.getScreenPosition(), seconds, hit);
    else
        showKeyChooser (juce::Rectangle<int> (event.getScreenX(), event.getScreenY(), 1, 1), seconds, hit);
}

void SignatureTrack::mouseDrag (const juce::MouseEvent& event)
{
    if (! tempoDrag)
        return;

    // Vorschau: Das Modell ändert sich erst beim Loslassen (ein Undo-Schritt, keine Umbauten).
    tempoDrag->bpm = bpmForY (event.position.y);

    if (tempoDrag->index > 0)
        tempoDrag->seconds = secondsForX (event.x, true);

    tempoDrag->moved = true;
    repaint();
}

void SignatureTrack::mouseUp (const juce::MouseEvent&)
{
    if (! tempoDrag)
        return;

    const auto drag = *tempoDrag;
    tempoDrag.reset();

    if (! drag.moved || drag.index < 0 || drag.index >= static_cast<int> (tempoPoints.size()))
        return;

    const auto& point = tempoPoints[static_cast<std::size_t> (drag.index)];

    if (const auto result = signature.setTempoPoint (drag.index, drag.bpm, point.ramp); ! result)
        reportError (result.error());

    const double previousSeconds = point.seconds;

    if (drag.index > 0 && std::abs (drag.seconds - previousSeconds) > 1.0e-6)
        if (const auto result = signature.moveTempoPoint (drag.index, drag.seconds); ! result)
            reportError (result.error());

    // Beim Verschieben über einen Nachbarn hinweg ändert sich der Index; die Auswahl bleibt am Punkt.
    refresh();
    selectTempoPoint (findTempoPointNear (drag.index > 0 ? drag.seconds : previousSeconds));
}

bool SignatureTrack::keyPressed (const juce::KeyPress& key)
{
    if (selectedTempoPoint < 0 || selectedTempoPoint >= static_cast<int> (tempoPoints.size()))
        return false;

    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        removeSelectedTempoPoint();
        return true; // nie an die Clip-Auswahl im Arrangement weiterreichen
    }

    if (key == juce::KeyPress::returnKey)
    {
        showTempoEditor();
        return true;
    }

    if (key == juce::KeyPress::escapeKey)
    {
        selectTempoPoint (-1);
        return true;
    }

    const bool up = key.isKeyCode (juce::KeyPress::upKey);

    if (up || key.isKeyCode (juce::KeyPress::downKey))
    {
        // Ganze BPM, mit Shift Zehntel; das Ergebnis liegt auf dem Zehntel (gezogene Werte sind krumm).
        const double step = (up ? 1.0 : -1.0) * (key.getModifiers().isShiftDown() ? 0.1 : 1.0);
        const double bpm = tempoPoints[static_cast<std::size_t> (selectedTempoPoint)].bpm;
        setSelectedTempo (std::round ((bpm + step) * 10.0) / 10.0);
        return true;
    }

    return false;
}

void SignatureTrack::mouseDoubleClick (const juce::MouseEvent& event)
{
    if (laneAt (event.y) != Lane::tempo)
        return;

    const int hit = findTempoPointAt (event.getPosition());

    if (hit < 0)
        return;

    tempoDrag.reset();
    toggleRamp (hit);
}

void SignatureTrack::showTempoMenu (juce::Point<int> screenPosition)
{
    if (selectedTempoPoint < 0 || selectedTempoPoint >= static_cast<int> (tempoPoints.size()))
        return;

    enum
    {
        setTempo = 1,
        ramp,
        remove
    };

    const auto& point = tempoPoints[static_cast<std::size_t> (selectedTempoPoint)];
    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String (point.bpm, 2) + " BPM");
    menu.addItem (setTempo, TRANS ("Set tempo...\tEnter"));
    menu.addItem (ramp, TRANS ("Ramp to the next point"), true, point.ramp);
    menu.addSeparator();
    // Der erste Punkt ist das Tempo am Projektanfang; Tracktion braucht ihn.
    menu.addItem (remove, TRANS ("Remove tempo point\tDel"), selectedTempoPoint > 0);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPosition.x, screenPosition.y, 1, 1 }),
                        [safeThis = juce::Component::SafePointer (this)] (int chosen)
                        {
                            if (safeThis == nullptr)
                                return;

                            if (chosen == setTempo)
                                safeThis->showTempoEditor();
                            else if (chosen == ramp)
                                safeThis->toggleRamp (safeThis->selectedTempoPoint);
                            else if (chosen == remove)
                                safeThis->removeSelectedTempoPoint();
                        });
}

void SignatureTrack::showTempoEditor()
{
    if (selectedTempoPoint < 0 || selectedTempoPoint >= static_cast<int> (tempoPoints.size()))
        return;

    const auto& point = tempoPoints[static_cast<std::size_t> (selectedTempoPoint)];
    const auto centre = juce::Point<int> (xForSeconds (point.seconds), juce::roundToInt (yForBpm (point.bpm)));
    auto editor = std::make_unique<TempoEditor> (point.bpm,
                                                 [safeThis = juce::Component::SafePointer (this)] (double bpm)
                                                 {
                                                     if (safeThis != nullptr)
                                                         safeThis->setSelectedTempo (bpm);
                                                 });
    juce::CallOutBox::launchAsynchronously (
        std::move (editor), juce::Rectangle<int> (localPointToGlobal (centre), localPointToGlobal (centre)).expanded (4), nullptr);
}

void SignatureTrack::showTimeSignatureMenu (juce::Point<int> screenPosition, double seconds, int existingIndex)
{
    juce::PopupMenu menu;
    int id = 1;

    for (const auto& candidate : commonSignatures())
        menu.addItem (id++, juce::String (candidate.numerator) + "/" + juce::String (candidate.denominator));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screenPosition.x, screenPosition.y, 1, 1 }),
                        [this, seconds, existingIndex] (int choice)
                        {
                            if (choice <= 0)
                                return;

                            const auto chosen = commonSignatures()[static_cast<std::size_t> (choice - 1)];
                            if (existingIndex >= 0)
                            {
                                if (const auto result = signature.setTimeSignature (existingIndex, chosen); ! result)
                                    reportError (result.error());
                            }
                            else if (const auto inserted = signature.insertTimeSignature (seconds, chosen); ! inserted)
                            {
                                reportError (inserted.error());
                            }
                        });
}

void SignatureTrack::showKeyChooser (juce::Rectangle<int> screenArea, double seconds, int existingIndex)
{
    // Neuer Punkt entsteht sofort mit der Tonart an dieser Stelle; die Sprechblase ändert ihn dann.
    int index = existingIndex;

    if (index < 0)
    {
        const auto current = signature.getKeyAt (seconds);
        const auto inserted = signature.insertKey (seconds, current.rootNote, current.scale);

        if (! inserted)
        {
            reportError (inserted.error());
            return;
        }

        index = *inserted;
    }

    const auto key = index < static_cast<int> (keyPoints.size()) ? keyPoints[static_cast<std::size_t> (index)]
                                                                 : signature.getKeyAt (seconds);

    auto chooser =
        std::make_unique<KeyChooser> (key.rootNote,
                                      key.scale,
                                      [this, index] (int rootNote, services::ScaleKind scale)
                                      {
                                          if (const auto result = signature.setKey (index, rootNote, scale); ! result)
                                              reportError (result.error());
                                      });
    juce::CallOutBox::launchAsynchronously (std::move (chooser), screenArea, nullptr);
}

void SignatureTrack::reportError (const core::Error& error) const
{
    juce::Logger::writeToLog ("Signaturspur: " + services::errorText (error));

    if (onError)
        onError (services::errorText (error));
}

} // namespace fk::ui
