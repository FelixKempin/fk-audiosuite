#include "fk/ui/SampleEditor.h"

#include "fk/plugins/i18n/Text.h"
#include "fk/services/ErrorText.h"
#include "fk/ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace fk::ui
{

namespace
{
constexpr int toolbarHeight = 34;
constexpr int modeRowHeight = 44; ///< zweite Zeile mit den Reglern von Warp und Tonhöhe
constexpr int infoHeight = 22;
constexpr int keyboardWidth = 40; ///< Klaviatur links in der Tonhöhen-Ansicht

juce::String formatSeconds (double seconds)
{
    return juce::String (seconds, 3) + " s";
}
} // namespace

SampleEditor::SampleEditor (Services services)
    : clips (services.clips)
    , tracks (services.tracks)
    , waveforms (services.waveforms)
    , audioEdit (services.audioEdit)
    , timeline (services.timeline)
    , transport (services.transport)
    , preview (services.preview)
    , ruler (services.transport, services.timeline)
    , silenceButton (Icon::silence, TRANS ("Silence: mute a section (or the whole clip)"))
    , gainButton (Icon::gain, TRANS ("Amplify or attenuate (selection in dB)"))
    , normalizeButton (Icon::normalize, TRANS ("Normalize: set the peak of the section to 0 dBFS"))
    , fadeInButton (Icon::fadeIn, TRANS ("Fade in over the section"))
    , fadeOutButton (Icon::fadeOut, TRANS ("Fade out over the section"))
    , reverseButton (Icon::reverse, TRANS ("Reverse the section"))
    , phaseButton (Icon::phase, TRANS ("Invert phase"))
    , zoomInButton (Icon::plus, TRANS ("Zoom in (Ctrl+wheel)"))
    , zoomOutButton (Icon::minus, TRANS ("Zoom out (Ctrl+wheel)"))
    , zoomFitButton (Icon::zoomFit, TRANS ("Show the whole clip"))
    , editModeButton (TRANS ("Edit"))
    , warpModeButton (TRANS ("Warp"))
    , pitchModeButton (TRANS ("Pitch"))
    , findOnsetsButton (TRANS ("Find attacks"))
    , quantizeButton (TRANS ("Quantize audio"))
    , clearWarpButton (TRANS ("Remove warp"))
    , resetPitchButton (TRANS ("Reset notes"))
    , auditionButton (Icon::speaker, TRANS ("Audition: a note sounds when you click it and after every change"))
{
    using P = services::ClipService::AudioProcess;
    silenceButton.onClick = [this] { apply (P::silence); };
    gainButton.onClick = [this] { showGainMenu(); };
    normalizeButton.onClick = [this] { apply (P::normalize); };
    fadeInButton.onClick = [this] { apply (P::fadeIn); };
    fadeOutButton.onClick = [this] { apply (P::fadeOut); };
    reverseButton.onClick = [this] { apply (P::reverse); };
    phaseButton.onClick = [this] { apply (P::invertPhase); };
    zoomInButton.onClick = [this] { zoom (0.5, visibleStart + visibleLength / 2.0); };
    zoomOutButton.onClick = [this] { zoom (2.0, visibleStart + visibleLength / 2.0); };
    zoomFitButton.onClick = [this] { zoomToFit(); };

    infoLabel.setFont (juce::FontOptions (12.0f));
    infoLabel.setColour (juce::Label::textColourId, theme::textSecondary);

    for (auto* component : std::initializer_list<juce::Component*> { &silenceButton,
                                                                     &gainButton,
                                                                     &normalizeButton,
                                                                     &fadeInButton,
                                                                     &fadeOutButton,
                                                                     &reverseButton,
                                                                     &phaseButton,
                                                                     &zoomInButton,
                                                                     &zoomOutButton,
                                                                     &zoomFitButton,
                                                                     &infoLabel })
        addAndMakeVisible (component);

    // Die drei Ansichten.
    const auto setupMode = [this] (juce::TextButton& button, Mode buttonMode, const juce::String& tooltip)
    {
        button.setClickingTogglesState (true);
        button.setRadioGroupId (1);
        button.setTooltip (tooltip);
        button.onClick = [this, &button, buttonMode]
        {
            if (button.getToggleState())
                setMode (buttonMode);
        };
        addAndMakeVisible (button);
    };
    setupMode (editModeButton, Mode::edit, TRANS ("Edit the material: silence, gain, fades, reverse"));
    setupMode (warpModeButton, Mode::warp, TRANS ("Warp: move attacks in time with markers"));
    setupMode (pitchModeButton, Mode::pitch, TRANS ("Pitch: correct the notes of a single voice"));
    editModeButton.setToggleState (true, juce::dontSendNotification);

    const auto setupBar = [this] (juce::Slider& slider, juce::Label& label, const juce::String& name)
    {
        slider.setSliderStyle (juce::Slider::LinearBar);
        slider.setColour (juce::Slider::trackColourId, theme::accent.withAlpha (0.55f));
        slider.setColour (juce::Slider::textBoxOutlineColourId, theme::borderSubtle);
        label.setText (name, juce::dontSendNotification);
        label.setFont (juce::FontOptions (11.0f));
        label.setColour (juce::Label::textColourId, theme::textSecondary);
        label.setInterceptsMouseClicks (false, false);
        addChildComponent (slider);
        addChildComponent (label);
    };

    // Warp
    setupBar (sensitivitySlider, sensitivityLabel, TRANS ("Sensitivity"));
    sensitivitySlider.setRange (0.0, 100.0, 1.0);
    sensitivitySlider.setValue (50.0, juce::dontSendNotification);
    sensitivitySlider.setTextValueSuffix (" %");
    sensitivitySlider.setTooltip (TRANS ("How quiet an attack may be to still be found"));
    setupBar (strengthSlider, strengthLabel, TRANS ("Strength"));
    strengthSlider.setRange (0.0, 100.0, 1.0);
    strengthSlider.setValue (100.0, juce::dontSendNotification);
    strengthSlider.setTextValueSuffix (" %");
    strengthSlider.setTooltip (TRANS ("100 % puts every attack exactly on the grid, less keeps some of the feel"));

    gridLabel.setText (TRANS ("Grid"), juce::dontSendNotification);
    gridLabel.setFont (juce::FontOptions (11.0f));
    gridLabel.setColour (juce::Label::textColourId, theme::textSecondary);
    gridBox.addItemList ({ "1/4", "1/8", "1/16", "1/32", "1/8 T", "1/16 T" }, 1);
    gridBox.setSelectedId (3, juce::dontSendNotification);
    gridBox.setTooltip (TRANS ("Grid for quantizing, at the project tempo"));
    findOnsetsButton.setTooltip (TRANS ("Show the attacks of the recording as thin lines"));
    quantizeButton.setTooltip (TRANS ("Put a marker on every attack and pull it to the grid"));
    clearWarpButton.setTooltip (TRANS ("Remove all markers; the clip plays as recorded"));
    findOnsetsButton.onClick = [this] { findOnsets(); };
    quantizeButton.onClick = [this] { quantizeToGrid(); };
    clearWarpButton.onClick = [this]
    {
        markers.clear();
        commitWarp();
    };

    for (auto* component : std::initializer_list<juce::Component*> { &gridLabel, &gridBox, &findOnsetsButton, &quantizeButton, &clearWarpButton })
        addChildComponent (component);

    // Tonhöhe: Reihenfolge wie pitchField() in SampleEditorPitch.cpp.
    struct Bar
    {
        juce::String name;
        double minimum, maximum, step;
        const char* suffix;
        juce::String tooltip;
    };
    // Lange Texte bleiben auf einer Zeile: Die Übersetzungsprüfung liest sie als ein Stück.
    // clang-format off
    const std::array<Bar, numPitchSliders> bars { {
        { TRANS ("Quantize pitch"), 0.0, 100.0, 1.0, " %", TRANS ("Pull the note to the nearest semitone") },
        { TRANS ("Straighten"), 0.0, 100.0, 1.0, " %", TRANS ("Flatten the curve: 100 % removes vibrato and drift") },
        { TRANS ("Keep start"), 0.0, 50.0, 1.0, " %", TRANS ("Part of the note at the start that is not straightened (the way into the note)") },
        { TRANS ("Keep end"), 0.0, 50.0, 1.0, " %", TRANS ("Part of the note at the end that is not straightened (the way out of the note)") },
        { TRANS ("Tilt start"), -100.0, 100.0, 1.0, " ct", TRANS ("Raise or lower the start of the curve") },
        { TRANS ("Tilt end"), -100.0, 100.0, 1.0, " ct", TRANS ("Raise or lower the end of the curve") },
        { TRANS ("Smooth curve"), 0.0, 200.0, 1.0, " ms", TRANS ("Smooth fast wobble, slow movement stays") },
        { TRANS ("Formants"), -12.0, 12.0, 0.1, " st", TRANS ("Shift the formants: changes the colour of the voice, not the pitch") },
        { TRANS ("Note volume"), -24.0, 12.0, 0.1, " dB", TRANS ("Volume of the note") },
    } };
    // clang-format on

    for (std::size_t i = 0; i < numPitchSliders; ++i)
    {
        setupBar (pitchSliders[i], pitchLabels[i], bars[i].name);
        pitchSliders[i].setRange (bars[i].minimum, bars[i].maximum, bars[i].step);
        pitchSliders[i].setTextValueSuffix (bars[i].suffix);
        pitchSliders[i].setDoubleClickReturnValue (true, 0.0);
        pitchSliders[i].setTooltip (bars[i].tooltip);
        pitchSliders[i].onValueChange = [this, i] { pitchSliderChanged (i); };
        pitchSliders[i].onDragEnd = [this]
        {
            if (pitchDirty)
                commitPitch();
        };
    }

    resetPitchButton.setTooltip (TRANS ("Put the selected notes back as sung (without a selection: all notes)"));
    resetPitchButton.onClick = [this]
    {
        for (const auto note : notesToEdit())
            edits[note] = {};

        commitPitch();
    };
    addChildComponent (resetPitchButton);

    auditionButton.setClickingTogglesState (true);
    auditionButton.setToggleState (true, juce::dontSendNotification);
    auditionButton.setOnColour (theme::accent);
    auditionButton.onClick = [this]
    {
        if (! auditionButton.getToggleState())
        {
            preview.stop();
            auditionStopAt = 0;
        }
    };
    addChildComponent (auditionButton);

    // Lineal: Projektzeit = Clip-Anfang + Clip-Zeit.
    ruler.xToSeconds = [this] (double x)
    {
        const auto area = waveformArea();
        return (info ? info->startSeconds : 0.0) + visibleStart + visibleLength * x / juce::jmax (1, area.getWidth());
    };
    ruler.secondsToX = [this] (double seconds)
    {
        const auto area = waveformArea();
        return (seconds - (info ? info->startSeconds : 0.0) - visibleStart) / visibleLength * area.getWidth();
    };
    addChildComponent (ruler);

    tracks.addListener (*this);
    refresh();
    updateControls();
    startTimerHz (30);
}

SampleEditor::~SampleEditor()
{
    stopTimer();

    if (auditionStopAt != 0)
        preview.stop();

    tracks.removeListener (*this);
}

void SampleEditor::setClip (const juce::String& newTrackId, const juce::String& newClipId)
{
    trackId = newTrackId;
    clipId = newClipId;
    selection.reset();
    onsets.clear();
    selectedNotes.clear();
    analysis.reset();
    pitchDirty = false;
    shownFile = juce::File(); // Vorschau neu anlegen
    juce::MouseCursor::showWaitCursor(); // die Tonhöhen-Analyse einer neuen Aufnahme dauert
    refresh();
    juce::MouseCursor::hideWaitCursor();
    zoomToFit();
}

void SampleEditor::setMode (Mode newMode)
{
    mode = newMode;
    selection.reset();
    editModeButton.setToggleState (mode == Mode::edit, juce::dontSendNotification);
    warpModeButton.setToggleState (mode == Mode::warp, juce::dontSendNotification);
    pitchModeButton.setToggleState (mode == Mode::pitch, juce::dontSendNotification);
    juce::MouseCursor::showWaitCursor();
    refresh();
    juce::MouseCursor::hideWaitCursor();
    resized();
}

void SampleEditor::timerCallback()
{
    // Vorhören einer Note endet an ihrem Ende.
    if (auditionStopAt != 0 && juce::Time::getMillisecondCounter() >= auditionStopAt)
    {
        preview.stop();
        auditionStopAt = 0;
    }

    if (! isShowing())
        return;

    // Abspielposition: als Strich über der Wellenform und als Marke im Lineal.
    std::optional<double> position;
    const auto projectSeconds = transport.getPositionSeconds();

    if (info)
        if (const auto clipSeconds = projectSeconds - info->startSeconds; clipSeconds >= 0.0 && clipSeconds <= info->lengthSeconds)
            position = clipSeconds;

    ruler.setPlayheadSeconds (info ? std::optional (projectSeconds) : std::nullopt);

    if (position == playheadClipSeconds)
        return;

    const auto area = waveformArea();
    const auto strip = [this, area] (const std::optional<double>& clipSeconds)
    { return clipSeconds ? juce::Rectangle<int> (xForSeconds (*clipSeconds) - 2, area.getY(), 5, area.getHeight()) : juce::Rectangle<int>(); };
    repaint (strip (playheadClipSeconds));
    playheadClipSeconds = position;
    repaint (strip (playheadClipSeconds));
}

void SampleEditor::auditionNote (std::size_t note)
{
    if (! auditionButton.getToggleState() || ! info || analysis == nullptr || note >= analysis->notes.size())
        return;

    // Die Note aus der Datei, die der Clip gerade spielt (gleiche Länge wie das Original).
    const auto hop = analysis->curve.hopSeconds;
    const auto from = static_cast<double> (analysis->notes[note].firstFrame) * hop;
    const auto length = static_cast<double> (analysis->notes[note].length()) * hop;

    if (const auto result = preview.play (info->audioFile, from); ! result)
        return;

    auditionStopAt = juce::jmax (juce::uint32 { 1 }, juce::Time::getMillisecondCounter() + static_cast<juce::uint32> (juce::jmin (length, 5.0) * 1000.0));
}

void SampleEditor::reportError (const core::Error& error)
{
    if (onError)
        onError (services::errorText (error));
}

std::optional<services::ClipInfo> SampleEditor::currentClip() const
{
    if (auto* track = tracks.findTrack (trackId))
        for (const auto& clip : tracks.getClips (*track))
            if (clip.id == clipId && ! clip.isMidi)
                return clip;

    return std::nullopt;
}

void SampleEditor::tracksChanged()
{
    refresh();
}

void SampleEditor::contentChanged()
{
    refresh();
}

void SampleEditor::refresh()
{
    info = currentClip();

    // Neue Datei (nach einer Bearbeitung oder anderem Clip): Vorschau neu aufbauen.
    if (! info)
    {
        thumbnail.reset();
        shownFile = juce::File();
    }
    else if (info->audioFile != shownFile)
    {
        shownFile = info->audioFile;
        thumbnail = waveforms.createThumbnail (shownFile, *this);
    }

    loadWarp();

    if (mode == Mode::pitch && ! pitchDirty)
        loadPitch();

    updateControls();
    updateInfoText();
    repaint();
}

void SampleEditor::updateControls()
{
    const bool hasClip = info.has_value();
    const bool warped = ! markers.empty();
    const bool canEdit = hasClip && ! info->followsTempo && ! info->reversed && ! warped;

    for (auto* button :
         { &silenceButton, &gainButton, &normalizeButton, &fadeInButton, &fadeOutButton, &reverseButton, &phaseButton })
    {
        button->setVisible (mode == Mode::edit);
        button->setEnabled (canEdit);
    }

    const bool canShape = hasClip && ! info->reversed;

    for (auto* component : std::initializer_list<juce::Component*> { &findOnsetsButton, &quantizeButton, &clearWarpButton, &gridBox, &gridLabel, &sensitivitySlider, &sensitivityLabel, &strengthSlider, &strengthLabel })
    {
        component->setVisible (mode == Mode::warp);
        component->setEnabled (canShape);
    }

    clearWarpButton.setEnabled (canShape && warped);
    const bool hasNotes = canShape && analysis != nullptr && ! analysis->notes.empty();

    for (std::size_t i = 0; i < numPitchSliders; ++i)
    {
        pitchSliders[i].setVisible (mode == Mode::pitch);
        pitchLabels[i].setVisible (mode == Mode::pitch);
        pitchSliders[i].setEnabled (hasNotes);
    }

    auditionButton.setVisible (mode == Mode::pitch);
    ruler.setVisible (hasClip);
    ruler.repaint();
    resetPitchButton.setVisible (mode == Mode::pitch);
    resetPitchButton.setEnabled (hasNotes);
}

void SampleEditor::updateInfoText()
{
    if (! info)
    {
        infoLabel.setText ({}, juce::dontSendNotification);
        return;
    }

    auto text = info->name + "  |  " + info->audioFile.getFileName() + "  |  " +
                plugins::i18n::format (TRANS ("Length {value}"), { { "value", formatSeconds (info->lengthSeconds) } });

    // Lange Texte bleiben auf einer Zeile: Die Übersetzungsprüfung liest sie als ein Stück.
    // clang-format off
    switch (mode)
    {
        case Mode::edit:
            if (selection)
                text << "  |  " << plugins::i18n::format (TRANS ("Selection {from} to {to}"), { { "from", formatSeconds (selection->first) }, { "to", formatSeconds (selection->second) } });
            else
                text << "  |  " << TRANS ("Drag to select a section; without a selection everything applies to the whole clip");

            if (info->followsTempo || info->reversed)
                text << "  |  " << TRANS ("Editing only works when the clip does not follow the tempo and plays forwards");
            else if (! markers.empty())
                text << "  |  " << TRANS ("Remove the warp before editing the material");
            break;

        case Mode::warp:
            text << "  |  " << plugins::i18n::format (TRANS ("Warp markers: {count}"), { { "count", juce::String (markers.size()) } });

            if (! onsets.empty())
                text << "  |  " << plugins::i18n::format (TRANS ("Attacks found: {count}"), { { "count", juce::String (onsets.size()) } });

            text << "  |  " << TRANS ("Double-click sets or removes a marker, dragging moves it");
            break;

        case Mode::pitch:
            if (pitchProblem.isNotEmpty())
                text << "  |  " << pitchProblem;
            else if (analysis != nullptr)
                text << "  |  " << plugins::i18n::format (TRANS ("Notes: {count}, selected: {selected}"), { { "count", juce::String (analysis->notes.size()) }, { "selected", juce::String (selectedNotes.size()) } })
                     << "  |  " << TRANS ("Drag a note up or down (Shift: fine), double-click snaps it to the semitone; without a selection the controls apply to all notes");
            break;
    }
    // clang-format on

    infoLabel.setText (text, juce::dontSendNotification);
}

void SampleEditor::apply (services::ClipService::AudioProcess process, float gainDb)
{
    if (! info)
        return;

    std::optional<services::ClipService::ClipRange> range;

    if (selection)
        range = services::ClipService::ClipRange { selection->first, selection->second };

    if (const auto result = clips.processAudio ({ clipId }, process, range, gainDb); ! result)
        reportError (result.error());
}

void SampleEditor::showGainMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (selection ? TRANS ("Amplify section") : TRANS ("Amplify whole clip"));
    const float choices[] = { 6.0f, 3.0f, 1.0f, -1.0f, -3.0f, -6.0f, -12.0f };

    for (int i = 0; i < 7; ++i)
        menu.addItem (i + 1, (choices[i] > 0.0f ? "+" : "") + juce::String (choices[i], 0) + " dB");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gainButton),
                        [safeThis = juce::Component::SafePointer (this), choices] (int chosen)
                        {
                            if (safeThis != nullptr && chosen > 0)
                                safeThis->apply (services::ClipService::AudioProcess::gain, choices[chosen - 1]);
                        });
}

juce::Rectangle<int> SampleEditor::waveformArea() const
{
    return getLocalBounds()
        .withTrimmedTop (toolbarHeight + (mode == Mode::edit ? 0 : modeRowHeight) + EditorRuler::preferredHeight)
        .withTrimmedBottom (infoHeight)
        .reduced (theme::spacingSmall)
        .withTrimmedLeft (mode == Mode::pitch ? keyboardWidth : 0);
}

double SampleEditor::warpedOfClipTime (double clipSeconds) const
{
    return info ? info->offsetSeconds + clipSeconds * info->speedRatio : clipSeconds;
}

double SampleEditor::clipTimeOfWarped (double warpedSeconds) const
{
    return info ? (warpedSeconds - info->offsetSeconds) / info->speedRatio : warpedSeconds;
}

double SampleEditor::sourceOfClipTime (double clipSeconds) const
{
    return warpMap.toSource (warpedOfClipTime (clipSeconds));
}

double SampleEditor::clipTimeOfSource (double sourceSeconds) const
{
    return clipTimeOfWarped (warpMap.toWarped (sourceSeconds));
}

double SampleEditor::secondsAtX (int x) const
{
    const auto area = waveformArea();
    return visibleStart + visibleLength * static_cast<double> (x - area.getX()) / juce::jmax (1, area.getWidth());
}

int SampleEditor::xForSeconds (double seconds) const
{
    const auto area = waveformArea();
    return area.getX() + static_cast<int> ((seconds - visibleStart) / visibleLength * area.getWidth());
}

void SampleEditor::zoom (double factor, double anchorSeconds)
{
    if (! info)
        return;

    const auto newLength = juce::jlimit (0.005, juce::jmax (0.01, info->lengthSeconds), visibleLength * factor);
    const auto anchorRatio = (anchorSeconds - visibleStart) / visibleLength;
    visibleLength = newLength;
    visibleStart = juce::jlimit (
        0.0, juce::jmax (0.0, info->lengthSeconds - visibleLength), anchorSeconds - anchorRatio * newLength);
    ruler.repaint();
    repaint();
}

void SampleEditor::zoomToFit()
{
    visibleStart = 0.0;
    visibleLength = info ? juce::jmax (0.01, info->lengthSeconds) : 1.0;
    ruler.repaint();
    repaint();
}

void SampleEditor::drawWaveform (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour colour) const
{
    if (! info || thumbnail == nullptr || thumbnail->getTotalLength() <= 0.0)
        return;

    g.setColour (colour);
    const auto from = warpedOfClipTime (visibleStart);
    const auto to = warpedOfClipTime (visibleStart + visibleLength);

    if (markers.empty())
    {
        thumbnail->drawChannels (g, area, from, to, 1.0f);
        return;
    }

    // Verbogen: zwischen zwei Markern ist die Aufnahme gleichmäßig gestreckt, also stückweise zeichnen.
    std::vector<double> cuts { from };

    for (const auto& marker : markers)
        if (marker.warpedSeconds > from && marker.warpedSeconds < to)
            cuts.push_back (marker.warpedSeconds);

    cuts.push_back (to);

    for (std::size_t i = 0; i + 1 < cuts.size(); ++i)
    {
        const auto x1 = xForSeconds (clipTimeOfWarped (cuts[i]));
        const auto x2 = xForSeconds (clipTimeOfWarped (cuts[i + 1]));

        if (x2 > x1)
            thumbnail->drawChannels (g,
                                     { x1, area.getY(), x2 - x1, area.getHeight() },
                                     warpMap.toSource (cuts[i]),
                                     warpMap.toSource (cuts[i + 1]),
                                     1.0f);
    }
}

void SampleEditor::drawTimeAxis (juce::Graphics& g, juce::Rectangle<int> area) const
{
    g.setColour (theme::textSecondary);
    g.setFont (juce::FontOptions (10.0f));
    // Schritt 1, 2 oder 5 mal Zehnerpotenz, mindestens 60 Pixel zwischen zwei Marken.
    auto step = std::pow (10.0, std::floor (std::log10 (juce::jmax (0.001, visibleLength / 20.0))));

    for (const auto factor : { 2.0, 2.5, 2.0, 2.0, 2.5, 2.0, 2.0, 2.5, 2.0 })
        if (visibleLength / step * 60.0 > area.getWidth())
            step *= factor;

    for (auto t = std::ceil (visibleStart / step) * step; t < visibleStart + visibleLength; t += step)
    {
        const auto x = xForSeconds (t);
        g.drawVerticalLine (x, static_cast<float> (area.getBottom() - 6), static_cast<float> (area.getBottom()));
        g.drawText (
            juce::String (t, step < 1.0 ? 2 : 0), x + 2, area.getBottom() - 16, 60, 12, juce::Justification::left);
    }
}

void SampleEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::backgroundPanel);
    const auto area = waveformArea();
    g.setColour (theme::backgroundInput);
    g.fillRect (area);

    if (! info)
    {
        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (TRANS ("Double-click an audio clip in the arrangement to edit it here."),
                    area,
                    juce::Justification::centred);
        return;
    }

    switch (mode)
    {
        case Mode::edit:
            // Auswahl unter der Wellenform, damit die Kurve lesbar bleibt.
            if (selection)
            {
                const auto x1 = xForSeconds (selection->first);
                const auto x2 = xForSeconds (selection->second);
                g.setColour (theme::accent.withAlpha (0.25f));
                g.fillRect (juce::Rectangle<int> (x1, area.getY(), juce::jmax (1, x2 - x1), area.getHeight())
                                .getIntersection (area));
            }

            drawWaveform (g, area, theme::accent);
            break;

        case Mode::warp:
            drawWaveform (g, area, theme::accent);
            paintWarp (g, area);
            break;

        case Mode::pitch:
            paintPitch (g, area);
            break;
    }

    drawTimeAxis (g, area);

    // Abspielposition des Projekts.
    if (playheadClipSeconds)
        if (const int x = xForSeconds (*playheadClipSeconds); x >= area.getX() && x <= area.getRight())
        {
            g.setColour (theme::textPrimary);
            g.fillRect (x, area.getY(), 1, area.getHeight());
        }
}

void SampleEditor::resized()
{
    auto bar = getLocalBounds().removeFromTop (toolbarHeight).reduced (theme::spacingSmall);

    for (auto* button : { &editModeButton, &warpModeButton, &pitchModeButton })
        button->setBounds (bar.removeFromLeft (76));

    bar.removeFromLeft (theme::spacingMedium);

    if (mode == Mode::edit)
    {
        for (auto* button : { &silenceButton,
                              &gainButton,
                              &normalizeButton,
                              &fadeInButton,
                              &fadeOutButton,
                              &reverseButton,
                              &phaseButton })
        {
            button->setBounds (bar.removeFromLeft (30));
            bar.removeFromLeft (theme::spacingSmall);
        }

        bar.removeFromLeft (theme::spacingMedium);
    }

    for (auto* button : { &zoomInButton, &zoomOutButton, &zoomFitButton })
    {
        button->setBounds (bar.removeFromLeft (30));
        bar.removeFromLeft (theme::spacingSmall);
    }

    bar.removeFromLeft (theme::spacingMedium);
    auditionButton.setBounds (bar.removeFromLeft (30));

    const auto wave = waveformArea();
    ruler.setBounds (wave.getX(), wave.getY() - EditorRuler::preferredHeight, wave.getWidth(), EditorRuler::preferredHeight);

    // Zweite Zeile: je Regler der Name oben, der Balken darunter; Knöpfe unten bündig.
    auto row = getLocalBounds()
                   .withTrimmedTop (toolbarHeight)
                   .removeFromTop (modeRowHeight)
                   .reduced (theme::spacingSmall, 2);
    constexpr int labelHeight = 14;
    const auto place = [&row] (juce::Component& control, juce::Label* label, int width)
    {
        auto cell = row.removeFromLeft (width);
        row.removeFromLeft (theme::spacingMedium);

        if (label != nullptr)
            label->setBounds (cell.removeFromTop (labelHeight));
        else
            cell.removeFromTop (labelHeight);

        control.setBounds (cell);
    };

    if (mode == Mode::warp)
    {
        place (findOnsetsButton, nullptr, 130);
        place (sensitivitySlider, &sensitivityLabel, 110);
        place (gridBox, &gridLabel, 84);
        place (strengthSlider, &strengthLabel, 110);
        place (quantizeButton, nullptr, 150);
        place (clearWarpButton, nullptr, 130);
    }
    else if (mode == Mode::pitch)
    {
        const int resetWidth = 130;
        const int width = juce::jlimit (
            60,
            110,
            (row.getWidth() - resetWidth) / static_cast<int> (numPitchSliders) - theme::spacingMedium);

        for (std::size_t i = 0; i < numPitchSliders; ++i)
            place (pitchSliders[i], &pitchLabels[i], width);

        place (resetPitchButton, nullptr, resetWidth);
    }

    infoLabel.setBounds (getLocalBounds().removeFromBottom (infoHeight).reduced (theme::spacingSmall, 0));
}

void SampleEditor::mouseDown (const juce::MouseEvent& event)
{
    if (! info || ! waveformArea().contains (event.getPosition()))
        return;

    dragAnchor = juce::jlimit (0.0, info->lengthSeconds, secondsAtX (event.x));
    selection.reset();

    if (mode == Mode::warp)
    {
        draggedMarker = markerAt (event.x);
        markerMoved = false;

        // Rechtsklick auf einen Marker nimmt ihn weg.
        if (draggedMarker >= 0 && event.mods.isPopupMenu())
        {
            markers.erase (markers.begin() + draggedMarker);
            draggedMarker = -1;
            commitWarp();
        }

        return;
    }

    if (mode == Mode::pitch)
    {
        const int note = noteAt (event.getPosition());
        draggingNotes = false;

        if (note >= 0)
        {
            const auto index = static_cast<std::size_t> (note);

            if (event.mods.isShiftDown() && selectedNotes.contains (index))
                selectedNotes.erase (index);
            else
            {
                if (! event.mods.isShiftDown() && ! selectedNotes.contains (index))
                    selectedNotes.clear();

                selectedNotes.insert (index);
                auditionNote (index);
                draggingNotes = true;
                dragStartShifts.clear();

                for (const auto& edit : edits)
                    dragStartShifts.push_back (edit.shiftSemitones);
            }
        }
        else if (! event.mods.isShiftDown())
            selectedNotes.clear();

        notesMoved = false;
        updatePitchSliders();
    }

    updateInfoText();
    repaint();
}

void SampleEditor::mouseDrag (const juce::MouseEvent& event)
{
    if (! info || event.getDistanceFromDragStart() < 3)
        return;

    if (mode == Mode::warp)
    {
        if (draggedMarker < 0)
            return;

        // Nur so weit, wie es erlaubt ist: Die Nachbarn (oder Anfang und Ende) bleiben stehen, und
        // kein Abschnitt wird mehr als vierfach gestreckt oder gestaucht. An der Grenze bleibt der
        // Marker stehen.
        const auto index = static_cast<std::size_t> (draggedMarker);
        const auto source = markers[index].sourceSeconds;
        const dsp::warp::WarpMarker before = index > 0 ? markers[index - 1] : dsp::warp::WarpMarker {};
        const dsp::warp::WarpMarker after =
            index + 1 < markers.size() ? markers[index + 1] : dsp::warp::WarpMarker { sourceLength, warpedEnd };
        constexpr double limit = dsp::warp::WarpMap::maxStretch * 0.999; // knapp unter der Grenze
        const auto lowest = juce::jmax (before.warpedSeconds + (source - before.sourceSeconds) / limit,
                                        after.warpedSeconds - (after.sourceSeconds - source) * limit);
        const auto highest = juce::jmin (before.warpedSeconds + (source - before.sourceSeconds) * limit,
                                         after.warpedSeconds - (after.sourceSeconds - source) / limit);

        if (lowest > highest)
            return;

        markers[index].warpedSeconds = juce::jlimit (lowest, highest, warpedOfClipTime (secondsAtX (event.x)));
        rebuildWarpMap();
        markerMoved = true;
        repaint();
        return;
    }

    if (mode == Mode::pitch && draggingNotes)
    {
        const auto rowHeight = static_cast<float> (waveformArea().getHeight()) / visibleSemitones;
        auto delta = -static_cast<float> (event.getDistanceFromDragStartY()) / rowHeight;

        if (! event.mods.isShiftDown())
            delta = std::round (delta); // ganze Halbtöne; mit Umschalt frei

        notesMoved = delta != 0.0f;

        for (const auto note : selectedNotes)
            if (note < edits.size() && note < dragStartShifts.size())
                edits[note].shiftSemitones = dragStartShifts[note] + delta;

        pitchDirty = true;
        updatePitchPreview();
        updatePitchSliders();
        return;
    }

    const auto current = juce::jlimit (0.0, info->lengthSeconds, secondsAtX (event.x));
    selection = std::pair { juce::jmin (dragAnchor, current), juce::jmax (dragAnchor, current) };
    updateInfoText();
    repaint();
}

void SampleEditor::mouseUp (const juce::MouseEvent&)
{
    if (mode == Mode::warp)
    {
        const bool moved = draggedMarker >= 0 && markerMoved;
        draggedMarker = -1;

        if (moved)
            commitWarp();

        return;
    }

    if (mode == Mode::pitch)
    {
        if (draggingNotes)
        {
            draggingNotes = false;

            if (notesMoved)
                commitPitch();
            else if (pitchDirty)
            {
                pitchDirty = false; // hin und zurück gezogen: nichts zu rechnen
                loadPitch();
            }
        }
        else if (selection && analysis != nullptr)
        {
            // Aufgezogener Bereich: alle Noten darin wählen.
            for (std::size_t i = 0; i < analysis->notes.size(); ++i)
            {
                const auto from = clipTimeOfSource (static_cast<double> (analysis->notes[i].firstFrame) * analysis->curve.hopSeconds);
                const auto to = clipTimeOfSource (static_cast<double> (analysis->notes[i].endFrame) * analysis->curve.hopSeconds);

                if (to > selection->first && from < selection->second)
                    selectedNotes.insert (i);
            }

            updatePitchSliders();
        }

        selection.reset();
        updateInfoText();
        repaint();
        return;
    }

    if (selection && selection->second - selection->first < 0.001)
        selection.reset();

    updateInfoText();
    repaint();
}

void SampleEditor::mouseDoubleClick (const juce::MouseEvent& event)
{
    if (! info || ! waveformArea().contains (event.getPosition()))
        return;

    if (mode == Mode::warp)
    {
        draggedMarker = -1;

        if (const int existing = markerAt (event.x); existing >= 0)
            markers.erase (markers.begin() + existing);
        else
        {
            // Neuer Marker: dort, wo die Stelle jetzt erklingt (der Klang ändert sich erst beim Ziehen).
            // Liegt ein gefundener Einschwinger in der Nähe, rastet der Marker darauf ein.
            auto source = sourceOfClipTime (secondsAtX (event.x));
            int nearest = 7;

            for (const auto onset : onsets)
                if (const int distance = std::abs (xForSeconds (clipTimeOfSource (onset)) - event.x); distance < nearest)
                {
                    nearest = distance;
                    source = onset;
                }

            const dsp::warp::WarpMarker marker { source, warpMap.toWarped (source) };
            markers.insert (std::ranges::upper_bound (markers, source, {}, &dsp::warp::WarpMarker::sourceSeconds), marker);
        }

        commitWarp();
        return;
    }

    if (mode == Mode::pitch)
    {
        const int note = noteAt (event.getPosition());

        if (note < 0)
            return;

        // Doppelklick: die gewählten Noten genau auf den Halbton, noch einmal nimmt es zurück.
        const float target = edits[static_cast<std::size_t> (note)].quantize >= 1.0f ? 0.0f : 1.0f;

        for (const auto index : notesToEdit())
            edits[index].quantize = target;

        draggingNotes = false;
        commitPitch();
    }
}

void SampleEditor::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (! info)
        return;

    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;

    if (event.mods.isCtrlDown())
    {
        zoom (delta > 0.0f ? 1.0 / 1.25 : 1.25, secondsAtX (event.x));
        return;
    }

    // Tonhöhen-Ansicht: Umschalt+Rad blättert durch die Tonhöhen.
    if (mode == Mode::pitch && event.mods.isShiftDown())
    {
        lowestSemitone = juce::jlimit (0.0f, 127.0f - visibleSemitones, lowestSemitone + (delta > 0.0f ? 2.0f : -2.0f));
        repaint();
        return;
    }

    visibleStart = juce::jlimit (
        0.0, juce::jmax (0.0, info->lengthSeconds - visibleLength), visibleStart - delta * visibleLength * 0.3);
    ruler.repaint();
    repaint();
}

} // namespace fk::ui
