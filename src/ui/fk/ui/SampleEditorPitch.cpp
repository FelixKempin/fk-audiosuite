// Tonhöhen-Ansicht des Sample-Editors: Notenbalken über einer Klaviatur, je Note einstellbar.

#include "fk/plugins/i18n/Text.h"
#include "fk/services/ErrorText.h"
#include "fk/ui/SampleEditor.h"
#include "fk/ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace fk::ui
{

namespace
{
constexpr int keyboardWidth = 40; ///< wie in SampleEditor.cpp

/// Das Feld einer Einstellung zum Regler mit dieser Nummer und der Faktor Regler → Feld.
struct PitchField
{
    float dsp::pitch::NoteEdit::*member;
    float scale;
};

PitchField pitchField (std::size_t index)
{
    using E = dsp::pitch::NoteEdit;

    switch (index)
    {
        case 0:
            return { &E::quantize, 0.01f };
        case 1:
            return { &E::straighten, 0.01f };
        case 2:
            return { &E::keepStart, 0.01f };
        case 3:
            return { &E::keepEnd, 0.01f };
        case 4:
            return { &E::tiltStartCents, 1.0f };
        case 5:
            return { &E::tiltEndCents, 1.0f };
        case 6:
            return { &E::smoothMs, 1.0f };
        case 7:
            return { &E::formantSemitones, 1.0f };
        default:
            return { &E::gainDb, 1.0f };
    }
}

bool isBlackKey (int note)
{
    const int step = ((note % 12) + 12) % 12;
    return step == 1 || step == 3 || step == 6 || step == 8 || step == 10;
}
} // namespace

void SampleEditor::loadPitch()
{
    pitchProblem = {};

    if (! info)
    {
        analysis.reset();
        edits.clear();
        selectedNotes.clear();
        updatePitchPreview();
        return;
    }

    const auto result = audioEdit.analysePitch (clipId);

    if (! result)
    {
        analysis.reset();
        edits.clear();
        selectedNotes.clear();
        pitchProblem = services::errorText (result.error());
        updatePitchPreview();
        return;
    }

    const bool otherRecording = analysis != *result;
    analysis = *result;
    edits.assign (analysis->notes.size(), {});

    if (auto stored = audioEdit.getPitchEdits (clipId); stored && stored->size() == edits.size())
        edits = std::move (*stored);

    if (analysis->notes.empty())
        pitchProblem = TRANS ("No notes found. Pitch editing needs a single voice or instrument, not chords.");

    if (otherRecording)
        selectedNotes.clear();

    std::erase_if (selectedNotes, [this] (std::size_t note) { return note >= edits.size(); });
    pitchDirty = false;
    updatePitchPreview();
    updatePitchSliders();

    // Neue Aufnahme, oder eine Note liegt außerhalb der Anzeige: Ausschnitt anpassen.
    const bool outside = std::ranges::any_of (noteCentres,
                                              [this] (float centre) {
                                                  return centre < lowestSemitone + 0.5f ||
                                                         centre > lowestSemitone + visibleSemitones - 0.5f;
                                              });

    if (otherRecording || outside)
        fitPitchRange();
}

void SampleEditor::updatePitchPreview()
{
    editedSemitones.clear();
    noteCentres.clear();

    if (analysis != nullptr && ! analysis->notes.empty())
    {
        const auto correction = dsp::pitch::computeCorrection (analysis->curve, analysis->notes, edits);
        editedSemitones = dsp::pitch::correctedSemitones (analysis->curve, correction);

        // Der Balken liegt dort, wo die Note nach der Korrektur im Mittel klingt.
        for (const auto& note : analysis->notes)
        {
            double sum = 0.0;
            int count = 0;

            for (auto frame = note.firstFrame; frame < note.endFrame && frame < editedSemitones.size(); ++frame)
                if (editedSemitones[frame] > 0.0f)
                {
                    sum += static_cast<double> (editedSemitones[frame]);
                    ++count;
                }

            noteCentres.push_back (count > 0 ? static_cast<float> (sum / count) : note.centreSemitones);
        }
    }

    repaint();
}

void SampleEditor::commitPitch()
{
    if (! info || analysis == nullptr)
        return;

    juce::MouseCursor::showWaitCursor(); // rechnet die ganze Aufnahme neu
    const auto result = audioEdit.applyPitchEdits (clipId, edits);
    juce::MouseCursor::hideWaitCursor();
    pitchDirty = false;

    if (! result)
        reportError (result.error());

    refresh(); // bei einem Fehler zurück auf den gespeicherten Stand

    // So klingt es jetzt: die erste der bearbeiteten Noten aus der neu gerechneten Datei.
    if (result)
        if (const auto notes = notesToEdit(); ! notes.empty() && ! selectedNotes.empty())
            auditionNote (notes.front());
}

void SampleEditor::fitPitchRange()
{
    if (noteCentres.empty())
        return;

    const auto [lowest, highest] = std::ranges::minmax (noteCentres);
    const float span = juce::jmax (12.0f, std::ceil (highest) - std::floor (lowest) + 6.0f);
    visibleSemitones = span;
    lowestSemitone = juce::jlimit (0.0f, 127.0f - span, (lowest + highest) / 2.0f - span / 2.0f);
}

std::vector<std::size_t> SampleEditor::notesToEdit() const
{
    if (! selectedNotes.empty())
        return { selectedNotes.begin(), selectedNotes.end() };

    std::vector<std::size_t> all (edits.size());

    for (std::size_t i = 0; i < all.size(); ++i)
        all[i] = i;

    return all;
}

void SampleEditor::pitchSliderChanged (std::size_t index)
{
    const auto field = pitchField (index);
    const auto value = static_cast<float> (pitchSliders[index].getValue()) * field.scale;

    for (const auto note : notesToEdit())
        edits[note].*field.member = value;

    pitchDirty = true;
    updatePitchPreview();

    // Beim Ziehen nur die Vorschau; gerechnet wird beim Loslassen (onDragEnd) oder sofort bei
    // Rad, Doppelklick und Zahleneingabe.
    if (! pitchSliders[index].isMouseButtonDown())
        commitPitch();
}

void SampleEditor::updatePitchSliders()
{
    const auto notes = notesToEdit();
    const dsp::pitch::NoteEdit shown = notes.empty() ? dsp::pitch::NoteEdit {} : edits[notes.front()];

    for (std::size_t i = 0; i < numPitchSliders; ++i)
    {
        const auto field = pitchField (i);
        pitchSliders[i].setValue (static_cast<double> (shown.*field.member / field.scale), juce::dontSendNotification);
    }
}

int SampleEditor::getNumNotes() const noexcept
{
    return analysis != nullptr ? static_cast<int> (analysis->notes.size()) : 0;
}

float SampleEditor::yForSemitones (float semitones) const
{
    const auto area = waveformArea();
    return static_cast<float> (area.getBottom()) -
           (semitones - lowestSemitone) / visibleSemitones * static_cast<float> (area.getHeight());
}

juce::Rectangle<int> SampleEditor::getNoteBounds (int index) const
{
    if (analysis == nullptr || index < 0 || index >= getNumNotes() ||
        static_cast<std::size_t> (index) >= noteCentres.size())
        return {};

    const auto& note = analysis->notes[static_cast<std::size_t> (index)];
    const auto hop = analysis->curve.hopSeconds;
    const int x1 = xForSeconds (clipTimeOfSource (static_cast<double> (note.firstFrame) * hop));
    const int x2 = xForSeconds (clipTimeOfSource (static_cast<double> (note.endFrame) * hop));
    const float rowHeight = static_cast<float> (waveformArea().getHeight()) / visibleSemitones;
    const float centre = yForSemitones (noteCentres[static_cast<std::size_t> (index)]);
    return juce::Rectangle<float> (static_cast<float> (x1),
                                   centre - rowHeight / 2.0f,
                                   static_cast<float> (juce::jmax (3, x2 - x1)),
                                   rowHeight)
        .toNearestInt();
}

int SampleEditor::noteAt (juce::Point<int> position) const
{
    for (int i = 0; i < getNumNotes(); ++i)
        if (getNoteBounds (i).contains (position))
            return i;

    return -1;
}

void SampleEditor::paintPitch (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto keyboard =
        juce::Rectangle<int> (area.getX() - keyboardWidth, area.getY(), keyboardWidth, area.getHeight());
    const int firstNote = static_cast<int> (std::floor (lowestSemitone));
    const int lastNote = static_cast<int> (std::ceil (lowestSemitone + visibleSemitones));

    // Zeilen und Klaviatur: je Halbton eine Zeile, die Mitte der Zeile ist der genaue Ton.
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (keyboard.getUnion (area));
        g.setFont (juce::FontOptions (10.0f));

        for (int note = firstNote; note <= lastNote; ++note)
        {
            const float top = yForSemitones (static_cast<float> (note) + 0.5f);
            const float bottom = yForSemitones (static_cast<float> (note) - 0.5f);
            const bool black = isBlackKey (note);

            if (black)
            {
                g.setColour (theme::backgroundPanel.withAlpha (0.6f));
                g.fillRect (static_cast<float> (area.getX()), top, static_cast<float> (area.getWidth()), bottom - top);
            }

            g.setColour (black ? theme::backgroundBase : theme::textPrimary.withAlpha (0.8f));
            g.fillRect (static_cast<float> (keyboard.getX()),
                        top,
                        static_cast<float> (keyboard.getWidth() - 2),
                        bottom - top - 1.0f);

            if (note % 12 == 0 && bottom - top >= 9.0f)
            {
                g.setColour (theme::backgroundBase);
                g.drawText ("C" + juce::String (note / 12 - 1), // C4 = 60, wie im Key-Editor
                            juce::Rectangle<float> (static_cast<float> (keyboard.getX()),
                                                    top,
                                                    static_cast<float> (keyboard.getWidth() - 5),
                                                    bottom - top),
                            juce::Justification::centredRight);
            }

            g.setColour (theme::borderSubtle.withAlpha (note % 12 == 0 ? 1.0f : 0.4f));
            g.drawHorizontalLine (
                juce::roundToInt (bottom), static_cast<float> (area.getX()), static_cast<float> (area.getRight()));
        }
    }

    drawWaveform (g, area, theme::accent.withAlpha (0.16f));

    if (analysis == nullptr || analysis->notes.empty())
    {
        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (pitchProblem, area.reduced (theme::spacingLarge), juce::Justification::centred, 3);
        return;
    }

    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (area);

    // Aufgezogener Bereich zum Wählen.
    if (selection)
    {
        const auto x1 = xForSeconds (selection->first);
        const auto x2 = xForSeconds (selection->second);
        g.setColour (theme::textPrimary.withAlpha (0.12f));
        g.fillRect (x1, area.getY(), juce::jmax (1, x2 - x1), area.getHeight());
    }

    // Notenbalken.
    for (int i = 0; i < getNumNotes(); ++i)
    {
        const auto bounds = getNoteBounds (i).toFloat();

        if (bounds.getRight() < static_cast<float> (area.getX()) ||
            bounds.getX() > static_cast<float> (area.getRight()))
            continue;

        const bool selected = selectedNotes.contains (static_cast<std::size_t> (i));
        g.setColour (theme::accent.withAlpha (selected ? 0.85f : 0.45f));
        g.fillRoundedRectangle (bounds, 3.0f);

        if (selected)
        {
            g.setColour (theme::textPrimary);
            g.drawRoundedRectangle (bounds, 3.0f, 1.2f);
        }
    }

    // Die Kurven: gesungen (blass) und nach der Korrektur (hell). Höchstens zwei Punkte je Pixel.
    const auto hop = analysis->curve.hopSeconds;
    const auto frames = analysis->curve.size();
    const auto firstFrame = static_cast<std::size_t> (
        juce::jlimit (0.0, static_cast<double> (frames), sourceOfClipTime (visibleStart) / hop));
    const auto endFrame = static_cast<std::size_t> (
        juce::jlimit (0.0, static_cast<double> (frames), sourceOfClipTime (visibleStart + visibleLength) / hop + 1.0));
    const auto step = juce::jmax (
        std::size_t { 1 }, (endFrame - firstFrame) / static_cast<std::size_t> (juce::jmax (1, area.getWidth() * 2)));

    const auto drawCurve = [&] (const auto& semitonesAt, juce::Colour colour, float thickness)
    {
        juce::Path path;
        bool open = false;

        for (auto frame = firstFrame; frame < endFrame; frame += step)
        {
            const float semitones = semitonesAt (frame);

            if (semitones <= 0.0f)
            {
                open = false;
                continue;
            }

            const auto clipTime = clipTimeOfSource (static_cast<double> (frame) * hop);
            const auto x =
                static_cast<float> (area.getX() + (clipTime - visibleStart) / visibleLength * area.getWidth());
            const auto y = yForSemitones (semitones);

            if (open)
                path.lineTo (x, y);
            else
                path.startNewSubPath (x, y);

            open = true;
        }

        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (thickness));
    };

    drawCurve ([this] (std::size_t frame) { return analysis->curve.semitones (frame); },
               theme::textSecondary.withAlpha (0.6f),
               1.0f);
    drawCurve ([this] (std::size_t frame) { return frame < editedSemitones.size() ? editedSemitones[frame] : 0.0f; },
               theme::textPrimary,
               1.4f);
}

} // namespace fk::ui
