#include "fk/services/AudioEditService.h"

#include "fk/dsp/analysis/OnsetDetector.h"
#include "fk/dsp/pitch/PsolaShifter.h"
#include "fk/plugins/i18n/Text.h"
#include "fk/services/BakeLock.h"

#include <algorithm>
#include <span>

namespace fk::services
{

namespace
{
const juce::Identifier pitchSourceProperty ("fkPitchSource");
const juce::Identifier pitchEditsProperty ("fkPitchEdits");
constexpr double maxAnalysisSeconds = 20.0 * 60.0;
constexpr int valuesPerEdit = 10;

struct FileAudio
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 0.0;
};

core::Result<FileAudio> readFile (te::Engine& engine, const juce::File& file)
{
    auto& formats = engine.getAudioFileFormatManager().readFormatManager;
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
        return core::fail (core::ErrorCode::ioError,
                           plugins::i18n::format (TRANS ("The audio file is not readable: {path}"),
                                                  { { "path", file.getFullPathName() } })
                               .toStdString());

    if (static_cast<double> (reader->lengthInSamples) / reader->sampleRate > maxAnalysisSeconds)
        return core::fail (core::ErrorCode::invalidArgument,
                           TRANS ("The recording is longer than 20 minutes. Split the clip first.").toStdString());

    FileAudio audio;
    audio.sampleRate = reader->sampleRate;
    audio.buffer.setSize (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));

    if (reader->lengthInSamples > 0 &&
        ! reader->read (&audio.buffer, 0, static_cast<int> (reader->lengthInSamples), 0, true, true))
        return core::fail (core::ErrorCode::ioError, TRANS ("Could not read the audio file.").toStdString());

    return audio;
}

std::vector<float> monoOf (const juce::AudioBuffer<float>& buffer)
{
    std::vector<float> mono (static_cast<std::size_t> (buffer.getNumSamples()), 0.0f);
    const float scale = 1.0f / static_cast<float> (std::max (1, buffer.getNumChannels()));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const float* data = buffer.getReadPointer (channel);

        for (std::size_t i = 0; i < mono.size(); ++i)
            mono[i] += data[i] * scale;
    }

    return mono;
}

bool isNeutral (const dsp::pitch::NoteEdit& edit)
{
    return edit.shiftSemitones == 0.0f && edit.quantize == 0.0f && edit.straighten == 0.0f &&
           edit.tiltStartCents == 0.0f && edit.tiltEndCents == 0.0f && edit.smoothMs == 0.0f &&
           edit.formantSemitones == 0.0f && edit.gainDb == 0.0f;
}

/// Die Einstellungen als Text im Clip: je Note zehn Zahlen, mit Leerzeichen getrennt.
juce::String serialise (const std::vector<dsp::pitch::NoteEdit>& edits)
{
    juce::StringArray values;

    for (const auto& edit : edits)
        for (const float value : { edit.shiftSemitones,
                                   edit.quantize,
                                   edit.straighten,
                                   edit.keepStart,
                                   edit.keepEnd,
                                   edit.tiltStartCents,
                                   edit.tiltEndCents,
                                   edit.smoothMs,
                                   edit.formantSemitones,
                                   edit.gainDb })
            values.add (juce::String (value, 4));

    return values.joinIntoString (" ");
}

std::vector<dsp::pitch::NoteEdit> deserialise (const juce::String& text, std::size_t noteCount)
{
    std::vector<dsp::pitch::NoteEdit> edits (noteCount);
    const auto values = juce::StringArray::fromTokens (text, " ", "");

    for (std::size_t note = 0; note < noteCount && static_cast<int> ((note + 1) * valuesPerEdit) <= values.size();
         ++note)
    {
        const auto at = [&values, note] (int index)
        { return values[static_cast<int> (note) * valuesPerEdit + index].getFloatValue(); };
        edits[note] = { .shiftSemitones = at (0),
                        .quantize = at (1),
                        .straighten = at (2),
                        .keepStart = at (3),
                        .keepEnd = at (4),
                        .tiltStartCents = at (5),
                        .tiltEndCents = at (6),
                        .smoothMs = at (7),
                        .formantSemitones = at (8),
                        .gainDb = at (9) };
    }

    return edits;
}
} // namespace

AudioEditService::AudioEditService (ProjectService& service)
    : projectService (service)
{
}

te::WaveAudioClip* AudioEditService::findAudioClip (const juce::String& clipId) const
{
    if (auto* edit = projectService.getEdit())
        return dynamic_cast<te::WaveAudioClip*> (te::findClipForID (*edit, te::EditItemID::fromString (clipId)));

    return nullptr;
}

core::Result<void> AudioEditService::checkEditable (te::WaveAudioClip& clip) const
{
    if (auto* track = dynamic_cast<te::AudioTrack*> (clip.getClipTrack()))
        if (auto unlocked = bakeLock::checkClipsUnlocked (*track); ! unlocked)
            return unlocked;

    if (clip.getIsReversed())
        return core::fail (core::ErrorCode::invalidArgument,
                           TRANS ("Not possible on reversed clips. Turn off \"Reverse\" first.").toStdString());

    return {};
}

juce::File AudioEditService::originalFileOf (te::WaveAudioClip& clip) const
{
    const auto path = clip.state.getProperty (pitchSourceProperty).toString();

    if (path.isNotEmpty())
        if (const auto file = projectService.getProjectFolder().getChildFile (path); file.existsAsFile())
            return file;

    return clip.getOriginalFile();
}

juce::File AudioEditService::getOriginalFile (const juce::String& clipId) const
{
    if (auto* clip = findAudioClip (clipId))
        return originalFileOf (*clip);

    return {};
}

// ----- Warp -------------------------------------------------------------------------------------

core::Result<std::vector<double>> AudioEditService::detectOnsets (const juce::String& clipId, float sensitivity) const
{
    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("This is not an audio clip.").toStdString());

    const auto audio = readFile (clip->edit.engine, clip->getOriginalFile());

    if (! audio)
        return std::unexpected (audio.error());

    return dsp::analysis::detectOnsets (monoOf (audio->buffer), audio->sampleRate, sensitivity);
}

double AudioEditService::getSourceLengthSeconds (const juce::String& clipId) const
{
    if (auto* clip = findAudioClip (clipId))
        return clip->getWarpTimeManager().getSourceLength().inSeconds();

    return 0.0;
}

double AudioEditService::getWarpedLengthSeconds (const juce::String& clipId) const
{
    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return 0.0;

    auto& manager = clip->getWarpTimeManager();

    if (clip->getWarpTime())
        if (auto last = manager.getMarkers().getLast())
            return last->warpTime.inSeconds();

    return manager.getSourceLength().inSeconds();
}

core::Result<std::vector<dsp::warp::WarpMarker>> AudioEditService::getWarpMarkers (const juce::String& clipId) const
{
    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("This is not an audio clip.").toStdString());

    std::vector<dsp::warp::WarpMarker> markers;

    if (! clip->getWarpTime())
        return markers;

    // Der erste und der letzte Marker der Engine sind die festen Enden.
    const auto& all = clip->getWarpTimeManager().getMarkers();

    for (int i = 1; i + 1 < all.size(); ++i)
        markers.push_back ({ all[i]->sourceTime.inSeconds(), all[i]->warpTime.inSeconds() });

    return markers;
}

core::Result<void> AudioEditService::setWarpMarkers (const juce::String& clipId,
                                                     std::vector<dsp::warp::WarpMarker> markers)
{
    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("This is not an audio clip.").toStdString());

    if (auto editable = checkEditable (*clip); ! editable)
        return editable;

    auto& manager = clip->getWarpTimeManager();
    dsp::warp::WarpMap map (manager.getSourceLength().inSeconds());

    // Der Text bleibt auf einer Zeile: Die Übersetzungsprüfung liest ihn als ein Stück.
    // clang-format off
    if (! map.setMarkers (std::move (markers)))
        return core::fail (core::ErrorCode::invalidArgument,
                           TRANS ("These warp markers are not possible: they overtake each other or stretch a section more than four times.").toStdString());
    // clang-format on

    projectService.beginUndoStep (TRANS ("Warp audio"));

    if (clip->getTimeStretchMode() == te::TimeStretcher::disabled)
        clip->setTimeStretchMode (te::TimeStretcher::signalsmithDefault);

    // Die Engine hält immer einen Marker am Anfang und einen am Ende; dazwischen kommen unsere.
    manager.removeAllMarkers();

    for (const auto& marker : map.getMarkers())
        if (marker.sourceSeconds > 0.0 && marker.sourceSeconds < map.getSourceLength())
            manager.insertMarker (te::WarpMarker (te::TimePosition::fromSeconds (marker.sourceSeconds),
                                                  te::TimePosition::fromSeconds (marker.warpedSeconds)));

    // Das Ende: wohin die Karte das Ende der Aufnahme legt.
    const int last = manager.getMarkers().size() - 1;

    if (last > 0)
        manager.moveMarker (last, te::TimePosition::fromSeconds (map.toWarped (map.getSourceLength())));

    clip->setWarpTime (true);
    return {};
}

core::Result<void> AudioEditService::clearWarp (const juce::String& clipId)
{
    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("This is not an audio clip.").toStdString());

    if (auto editable = checkEditable (*clip); ! editable)
        return editable;

    projectService.beginUndoStep (TRANS ("Remove warp"));
    clip->getWarpTimeManager().removeAllMarkers();
    clip->setWarpTime (false);
    return {};
}

core::Result<int> AudioEditService::quantizeAudio (
    const juce::String& clipId, double gridSeconds, double gridOffsetSeconds, float strength, float sensitivity)
{
    if (gridSeconds <= 0.0)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("The grid is empty.").toStdString());

    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("This is not an audio clip.").toStdString());

    const auto onsets = detectOnsets (clipId, sensitivity);

    if (! onsets)
        return std::unexpected (onsets.error());

    const double length = clip->getWarpTimeManager().getSourceLength().inSeconds();
    auto markers = dsp::warp::quantizeOnsets (*onsets, length, gridSeconds, gridOffsetSeconds, strength);

    if (markers.empty())
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("No attacks found to quantize.").toStdString());

    // Das Ende bleibt, wo es ist: Der Clip wird nicht länger oder kürzer.
    markers.push_back ({ length, length });

    if (! dsp::warp::WarpMap::isValid (markers, length))
        markers.pop_back();

    const int count = static_cast<int> (markers.size());

    if (auto result = setWarpMarkers (clipId, std::move (markers)); ! result)
        return std::unexpected (result.error());

    return count;
}

// ----- Tonhöhe ----------------------------------------------------------------------------------

core::Result<std::shared_ptr<const PitchAnalysis>> AudioEditService::analysePitch (const juce::String& clipId) const
{
    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("This is not an audio clip.").toStdString());

    const auto file = originalFileOf (*clip);
    const auto key = file.getFullPathName() + "|" + juce::String (file.getLastModificationTime().toMilliseconds());

    if (const auto found = analyses.find (key); found != analyses.end())
        return found->second;

    const auto audio = readFile (clip->edit.engine, file);

    if (! audio)
        return std::unexpected (audio.error());

    auto analysis = std::make_shared<PitchAnalysis>();
    analysis->curve = dsp::pitch::analysePitch (monoOf (audio->buffer), audio->sampleRate);
    analysis->notes = dsp::pitch::segmentNotes (analysis->curve);
    analysis->lengthSeconds = static_cast<double> (audio->buffer.getNumSamples()) / audio->sampleRate;
    analyses[key] = analysis;
    return std::shared_ptr<const PitchAnalysis> (analysis);
}

core::Result<std::vector<dsp::pitch::NoteEdit>> AudioEditService::getPitchEdits (const juce::String& clipId) const
{
    const auto analysis = analysePitch (clipId);

    if (! analysis)
        return std::unexpected (analysis.error());

    auto* clip = findAudioClip (clipId);
    return deserialise (clip->state.getProperty (pitchEditsProperty).toString(), (*analysis)->notes.size());
}

core::Result<void> AudioEditService::applyPitchEdits (const juce::String& clipId,
                                                      const std::vector<dsp::pitch::NoteEdit>& edits)
{
    auto* clip = findAudioClip (clipId);

    if (clip == nullptr)
        return core::fail (core::ErrorCode::invalidArgument, TRANS ("This is not an audio clip.").toStdString());

    if (auto editable = checkEditable (*clip); ! editable)
        return editable;

    const auto analysis = analysePitch (clipId);

    if (! analysis)
        return std::unexpected (analysis.error());

    if ((*analysis)->notes.empty())
        return core::fail (
            core::ErrorCode::invalidArgument,
            TRANS ("No notes found. Pitch editing needs a single voice or instrument, not chords.").toStdString());

    const auto original = originalFileOf (*clip);
    auto* undo = &clip->edit.getUndoManager();

    // Alles neutral: zurück zum Original.
    if (std::ranges::all_of (edits, isNeutral))
    {
        projectService.beginUndoStep (TRANS ("Remove pitch editing"));
        clip->getSourceFileReference().setToFile (original, te::SourceFileReference::PathStyle::alwaysRelative, false);
        clip->state.removeProperty (pitchSourceProperty, undo);
        clip->state.removeProperty (pitchEditsProperty, undo);
        return {};
    }

    const auto audio = readFile (clip->edit.engine, original);

    if (! audio)
        return std::unexpected (audio.error());

    const auto correction = dsp::pitch::computeCorrection ((*analysis)->curve, (*analysis)->notes, edits);
    std::vector<std::span<const float>> channels;

    for (int channel = 0; channel < audio->buffer.getNumChannels(); ++channel)
        channels.emplace_back (audio->buffer.getReadPointer (channel),
                               static_cast<std::size_t> (audio->buffer.getNumSamples()));

    const auto shifted = dsp::pitch::psolaShift (channels, audio->sampleRate, (*analysis)->curve, correction);

    juce::AudioBuffer<float> output (audio->buffer.getNumChannels(), audio->buffer.getNumSamples());

    for (int channel = 0; channel < output.getNumChannels(); ++channel)
        output.copyFrom (
            channel, 0, shifted.channels[static_cast<std::size_t> (channel)].data(), output.getNumSamples());

    const auto audioFolder = projectService.getProjectFolder().getChildFile ("Audio");

    if (! audioFolder.createDirectory())
        return core::fail (core::ErrorCode::ioError, TRANS ("The Audio/ folder is missing.").toStdString());

    const auto file = audioFolder.getChildFile (original.getFileNameWithoutExtension() + " Tonhoehe.wav")
                          .getNonexistentSibling (false);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
    auto writer =
        wav.createWriterFor (stream,
                             juce::AudioFormatWriterOptions {}
                                 .withSampleRate (audio->sampleRate)
                                 .withNumChannels (output.getNumChannels())
                                 .withBitsPerSample (32)
                                 .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));

    if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (output, 0, output.getNumSamples()))
        return core::fail (
            core::ErrorCode::ioError,
            plugins::i18n::format (TRANS ("Could not write the file: {path}"), { { "path", file.getFullPathName() } })
                .toStdString());

    writer.reset(); // Datei schließen, bevor die Engine sie liest

    projectService.beginUndoStep (TRANS ("Edit pitch"));
    projectService.registerProjectFile (file);
    clip->state.setProperty (
        pitchSourceProperty, original.getRelativePathFrom (projectService.getProjectFolder()), undo);
    clip->state.setProperty (pitchEditsProperty, serialise (edits), undo);
    // Dieselbe Länge wie das Original: Versatz und Länge des Clips bleiben.
    clip->getSourceFileReference().setToFile (file, te::SourceFileReference::PathStyle::alwaysRelative, false);
    return {};
}

} // namespace fk::services
