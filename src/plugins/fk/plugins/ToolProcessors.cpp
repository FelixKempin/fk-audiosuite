#include "fk/plugins/ToolProcessors.h"

#include "fk/plugins/ParameterHelpers.h"
#include "fk/plugins/TunerView.h"
#include "fk/plugins/ui/Scenes.h"
#include "fk/plugins/ui/SpectrumView.h"
#include "fk/plugins/ui/TransferView.h"

#include <span>

namespace fk::plugins
{

namespace
{
constexpr auto frequencyId = "frequency";
constexpr auto thresholdId = "threshold";
constexpr auto rangeId = "range";
constexpr auto listenId = "listen";
constexpr auto attackId = "attack";
constexpr auto sustainId = "sustain";
constexpr auto outputId = "output";
constexpr auto driveId = "drive";
constexpr auto biasId = "bias";
constexpr auto bumpId = "bump";
constexpr auto toneId = "tone";
constexpr auto mixId = "mix";
constexpr auto referenceId = "reference";
constexpr auto muteId = "mute";

juce::String lufsText (const char* label, float value)
{
    return juce::String (label) + " " +
           (value <= dsp::analysis::LoudnessMeter::silenceLufs + 0.5f ? juce::String::fromUTF8 ("–")
                                                                      : juce::String (value, 1)) +
           " LUFS";
}
} // namespace

// Lange Tooltips bleiben auf einer Zeile: Die Übersetzungsprüfung liest den Text als ein Stück.
// clang-format off

// ---------------------------------------------------------------------------------------------
// FK De-Esser

DeEsserProcessor::DeEsserProcessor()
    : InternalPlugin (info(), createLayout())
    , frequencyHz (parameter (frequencyId)), thresholdDb (parameter (thresholdId))
    , rangeDb (parameter (rangeId)), listen (parameter (listenId))
{
}

InternalPlugin::Info DeEsserProcessor::info()
{
    return { .name = "FK De-Esser", .category = "Dynamik", .uniqueId = 0x464b0017 };
}

juce::AudioProcessorValueTreeState::ParameterLayout DeEsserProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (frequencyId, TRANS ("Frequency"), { 2000.0f, 12000.0f, 1.0f, 0.5f }, 6000.0f, "Hz"));
    layout.add (floatParameter (thresholdId, TRANS ("Threshold"), { -60.0f, 0.0f, 0.1f }, -30.0f, "dB"));
    layout.add (floatParameter (rangeId, TRANS ("Range"), { 0.0f, 24.0f, 0.1f }, 9.0f, "dB"));
    layout.add (boolParameter (listenId, TRANS ("Listen"), false));
    return layout;
}

void DeEsserProcessor::prepareToPlay (double sampleRate, int) { deEsser.prepare (sampleRate); }
void DeEsserProcessor::releaseResources() { deEsser.reset(); }

void DeEsserProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    inputProbe.push (buffer); // Eingangspegel für die Anzeige

    if (buffer.getNumChannels() < 2)
        return;

    deEsser.setFrequencyHz (frequencyHz.load());
    deEsser.setThresholdDb (thresholdDb.load());
    deEsser.setRangeDb (rangeDb.load());
    deEsser.setListen (listen.load() > 0.5f);
    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    deEsser.process ({ buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count });
    gainReductionDb.store (deEsser.getCurrentGainReductionDb());
}

float DeEsserProcessor::getGainReductionDb() const noexcept { return gainReductionDb.load(); }

ui::PanelDescription DeEsserProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeLevelHistoryScene (getParameterState(), { .readLevelDb = [this] { return inputProbe.readDb(); }, .readChangeDb = [this] { return getGainReductionDb(); }, .lineId = "threshold", .lineLabel = TRANS ("Threshold"), .amountId = {}, .minDb = -60.0f }); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("De-Esser"),
                   .controls = { ui::knob (frequencyId, TRANS ("Everything above this frequency is watched and lowered. Sibilance sits at 5 to 8 kHz; find it with Listen")),
                                 ui::knob (thresholdId, TRANS ("Highs louder than this are lowered")),
                                 ui::knob (rangeId, TRANS ("Largest reduction: keeps the voice from lisping")),
                                 ui::knob (listenId, TRANS ("Plays only the part the de-esser works on")),
                                 ui::gainReduction ([this] { return getGainReductionDb(); }) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Transient Shaper

TransientShaperProcessor::TransientShaperProcessor()
    : InternalPlugin (info(), createLayout())
    , attack (parameter (attackId)), sustain (parameter (sustainId)), outputDb (parameter (outputId))
{
}

InternalPlugin::Info TransientShaperProcessor::info()
{
    return { .name = "FK Transient Shaper", .category = "Dynamik", .uniqueId = 0x464b0018 };
}

juce::AudioProcessorValueTreeState::ParameterLayout TransientShaperProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (percentParameter (attackId, TRANS ("Attack"), 0.0f, -100.0f, 100.0f));
    layout.add (percentParameter (sustainId, TRANS ("Sustain"), 0.0f, -100.0f, 100.0f));
    layout.add (floatParameter (outputId, TRANS ("Output"), { -24.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    return layout;
}

void TransientShaperProcessor::prepareToPlay (double sampleRate, int) { shaper.prepare (sampleRate); }
void TransientShaperProcessor::releaseResources() { shaper.reset(); }

void TransientShaperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    shaper.setAttack (attack.load() * 0.01f);
    shaper.setSustain (sustain.load() * 0.01f);
    shaper.setOutputDb (outputDb.load());
    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    shaper.process ({ buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count });
}

ui::PanelDescription TransientShaperProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Display"),
                   .controls = {},
                   .scene = [this] { return ui::makeTransientScene (getParameterState(), "attack", "sustain"); },
                   .sceneHeight = 150 },
                 { .title = TRANS ("Transients"),
                   .controls = { ui::knob (attackId, TRANS ("The first milliseconds of every hit. Right: snappier, cuts through. Left: softer, further back")),
                                 ui::knob (sustainId, TRANS ("What rings after the hit. Right: more body and room. Left: shorter, drier")),
                                 ui::knob (outputId) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Tape

TapeProcessor::TapeProcessor()
    : InternalPlugin (info(), createLayout())
    , driveDb (parameter (driveId)), bias (parameter (biasId)), bumpDb (parameter (bumpId))
    , toneHz (parameter (toneId)), outputDb (parameter (outputId)), mix (parameter (mixId))
{
}

InternalPlugin::Info TapeProcessor::info()
{
    return { .name = "FK Tape", .category = "Verzerrung", .uniqueId = 0x464b0019 };
}

juce::AudioProcessorValueTreeState::ParameterLayout TapeProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (driveId, TRANS ("Drive"), { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    layout.add (percentParameter (biasId, TRANS ("Bias"), 20.0f));
    layout.add (floatParameter (bumpId, TRANS ("Head Bump"), { 0.0f, 6.0f, 0.1f }, 2.0f, "dB"));
    layout.add (floatParameter (toneId, TRANS ("Tone"), { 4000.0f, 20000.0f, 1.0f, 0.5f }, 16000.0f, "Hz"));
    layout.add (floatParameter (outputId, TRANS ("Output"), { -24.0f, 12.0f, 0.1f }, 0.0f, "dB"));
    layout.add (percentParameter (mixId, TRANS ("Mix"), 100.0f));
    return layout;
}

void TapeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tape.prepare (sampleRate, static_cast<std::size_t> (std::max (1, samplesPerBlock)));
    prepared = true;
    setLatencySamples (static_cast<int> (tape.getLatencySamples()));
}

void TapeProcessor::releaseResources() { tape.reset(); }

void TapeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || ! prepared)
        return;

    tape.setDriveDb (driveDb.load());
    tape.setBias (bias.load() * 0.01f);
    tape.setBumpDb (bumpDb.load());
    tape.setToneHz (toneHz.load());
    tape.setOutputDb (outputDb.load());
    tape.setMix (mix.load() * 0.01f);
    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    tape.process ({ buffer.getWritePointer (0), count }, { buffer.getWritePointer (1), count });
}

ui::PanelDescription TapeProcessor::describePanel()
{
    // Kennlinie mit Drive und Bias; eine eigene Instanz, damit die Anzeige den Audio-Thread nicht berührt.
    const auto transfer = [this] (float input)
    {
        dsp::nonlinear::TapeSaturation curve;
        curve.setDriveDb (driveDb.load());
        curve.setBias (bias.load() * 0.01f);
        return curve.shape (input);
    };

    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Curve"),
                   .scene = [transfer]
                   {
                       return std::make_unique<ui::TransferView> (
                           transfer,
                           ui::TransferView::Axis { -1.0f, 1.0f, TRANS ("Input"), { -1.0f, 0.0f, 1.0f } },
                           ui::TransferView::Axis { -1.0f, 1.0f, TRANS ("Output"), { -1.0f, 0.0f, 1.0f } });
                   },
                   .sceneHeight = 180 },
                 { .title = TRANS ("Tape"),
                   .controls = { ui::knob (driveId, TRANS ("How hard the tape is driven: denser, louder, peaks get rounded. The level stays roughly the same")),
                                 ui::knob (biasId, TRANS ("Shifts the operating point: adds second harmonic, warmer")),
                                 ui::knob (bumpId, TRANS ("The bass lift of a tape head around 80 Hz")),
                                 ui::knob (toneId, TRANS ("Tape loses highs above this frequency: lower = slower tape speed, darker")) } },
                 { .title = TRANS ("Output"),
                   .controls = { ui::knob (outputId), ui::knob (mixId) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Tuner

TunerProcessor::TunerProcessor()
    : InternalPlugin (info(), createLayout())
    , referenceHz (parameter (referenceId)), mute (parameter (muteId))
{
}

InternalPlugin::Info TunerProcessor::info()
{
    return { .name = "FK Tuner", .category = "Utility", .uniqueId = 0x464b001a };
}

juce::AudioProcessorValueTreeState::ParameterLayout TunerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (floatParameter (referenceId, TRANS ("Reference"), { 430.0f, 450.0f, 0.1f }, 440.0f, "Hz"));
    layout.add (boolParameter (muteId, TRANS ("Mute"), false));
    return layout;
}

void TunerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tracker.prepare (sampleRate);
    mono.assign (static_cast<std::size_t> (std::max (1, samplesPerBlock)), 0.0f);
    detectedHz.store (0.0f);
}

void TunerProcessor::releaseResources() { tracker.reset(); }

void TunerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || mono.empty())
        return;

    const auto total = static_cast<std::size_t> (buffer.getNumSamples());
    const float* left = buffer.getReadPointer (0);
    const float* right = buffer.getReadPointer (1);

    for (std::size_t start = 0; start < total; start += mono.size())
    {
        const std::size_t count = std::min (mono.size(), total - start);

        for (std::size_t i = 0; i < count; ++i)
            mono[i] = 0.5f * (left[start + i] + right[start + i]);

        tracker.process ({ mono.data(), count });
    }

    detectedHz.store (tracker.getFrequencyHz());

    if (mute.load() > 0.5f)
        buffer.clear();
}

TunerProcessor::Reading TunerProcessor::readingFor (float frequencyHz, float referenceHz)
{
    if (frequencyHz <= 0.0f || referenceHz <= 0.0f)
        return {};

    // MIDI-Notennummer: A4 (69) ist der Kammerton, je Halbton der Faktor 2^(1/12).
    const float exact = 69.0f + 12.0f * std::log2 (frequencyHz / referenceHz);
    const int nearest = juce::roundToInt (exact);
    static const std::array<const char*, 12> names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return { .hasNote = true,
             .name = juce::String (names[static_cast<std::size_t> (((nearest % 12) + 12) % 12)]) + juce::String (nearest / 12 - 1),
             .cents = (exact - static_cast<float> (nearest)) * 100.0f,
             .frequencyHz = frequencyHz };
}

TunerProcessor::Reading TunerProcessor::getReading() const
{
    return readingFor (detectedHz.load(), referenceHz.load());
}

ui::PanelDescription TunerProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Tuner"), .scene = [this] { return std::make_unique<TunerView> (*this); }, .sceneHeight = 170 },
                 { .title = TRANS ("Settings"),
                   .controls = { ui::knob (referenceId, TRANS ("Concert pitch: frequency of the A above middle C")),
                                 ui::knob (muteId, TRANS ("Silences the output while tuning")) } } } };
}

// ---------------------------------------------------------------------------------------------
// FK Meter

MeterProcessor::MeterProcessor()
    : InternalPlugin (info(), {})
{
}

InternalPlugin::Info MeterProcessor::info()
{
    return { .name = "FK Meter", .category = "Utility", .uniqueId = 0x464b001b };
}

void MeterProcessor::prepareToPlay (double sampleRate, int)
{
    loudness.prepare (sampleRate);
    spectrum.prepare (sampleRate);
    meterCoefficient = static_cast<float> (std::exp (-1.0 / (0.3 * sampleRate)));
    sumLeftRight = sumLeftLeft = sumRightRight = 0.0f;
}

void MeterProcessor::releaseResources() {}

void MeterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2)
        return;

    if (resetRequested.exchange (false))
        loudness.reset();

    const auto count = static_cast<std::size_t> (buffer.getNumSamples());
    const float* left = buffer.getReadPointer (0);
    const float* right = buffer.getReadPointer (1);
    loudness.process ({ left, count }, { right, count });
    spectrum.push (buffer);

    for (std::size_t i = 0; i < count; ++i)
    {
        sumLeftRight = meterCoefficient * sumLeftRight + (1.0f - meterCoefficient) * left[i] * right[i];
        sumLeftLeft = meterCoefficient * sumLeftLeft + (1.0f - meterCoefficient) * left[i] * left[i];
        sumRightRight = meterCoefficient * sumRightRight + (1.0f - meterCoefficient) * right[i] * right[i];
    }

    const float energy = std::sqrt (sumLeftLeft * sumRightRight);
    correlation.store (energy > 1e-12f ? juce::jlimit (-1.0f, 1.0f, sumLeftRight / energy) : 0.0f);
    momentary.store (loudness.getMomentaryLufs());
    shortTerm.store (loudness.getShortTermLufs());
    integrated.store (loudness.getIntegratedLufs());
    truePeak.store (loudness.getTruePeakDb());
}

float MeterProcessor::getMomentaryLufs() const noexcept { return momentary.load(); }
float MeterProcessor::getShortTermLufs() const noexcept { return shortTerm.load(); }
float MeterProcessor::getIntegratedLufs() const noexcept { return integrated.load(); }
float MeterProcessor::getTruePeakDb() const noexcept { return truePeak.load(); }
float MeterProcessor::getCorrelation() const noexcept { return correlation.load(); }
void MeterProcessor::resetMeasurement() noexcept { resetRequested.store (true); }

ui::PanelDescription MeterProcessor::describePanel()
{
    return { .title = info().name,
             .sections = {
                 { .title = TRANS ("Spectrum"),
                   .scene = [this]
                   {
                       auto view = std::make_unique<ui::SpectrumView> (spectrum);
                       view->setDecibelRange (-90.0f, 0.0f);
                       return view;
                   },
                   .sceneHeight = 220 },
                 { .title = TRANS ("Loudness"),
                   .controls = { ui::status ([this] { return lufsText ("M", getMomentaryLufs()); }),
                                 ui::status ([this] { return lufsText ("S", getShortTermLufs()); }) } },
                 { .title = TRANS ("Integrated"),
                   .controls = { ui::status ([this] { return lufsText ("I", getIntegratedLufs()); }),
                                 ui::action (TRANS ("Reset"), [this] { resetMeasurement(); }) } },
                 { .title = TRANS ("Peak and stereo"),
                   .controls = { ui::status ([this]
                                             {
                                                 const float peak = getTruePeakDb();
                                                 return "TP " + (peak <= -99.0f ? juce::String::fromUTF8 ("–") : juce::String (peak, 1)) + " dBTP";
                                             }),
                                 ui::status ([this]
                                             {
                                                 const float value = getCorrelation();
                                                 return TRANS ("Correlation") + " " + (value >= 0.0f ? "+" : "") + juce::String (value, 2);
                                             }) } } } };
}

// clang-format on

} // namespace fk::plugins
