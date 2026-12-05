#include "fk/plugins/FactoryPresets.h"

#include <cmath>
#include <map>

namespace fk::plugins
{

namespace
{
using Values = std::vector<std::pair<juce::String, float>>;
using Presets = std::vector<FactoryPreset>;

/// Grafischer EQ: Kurve über die Bänder, shape (0 = tiefstes Band, 1 = höchstes) liefert dB.
template <typename Shape>
Values graphicCurve (int bands, Shape shape)
{
    Values values;

    for (int band = 1; band <= bands; ++band)
    {
        const float position = static_cast<float> (band - 1) / static_cast<float> (bands - 1);
        values.emplace_back ("band" + juce::String (band), std::round (shape (position) * 2.0f) / 2.0f);
    }

    return values;
}

Presets graphicPresets (int bands)
{
    return {
        { "Smile", graphicCurve (bands, [] (float x) { return 5.0f * (2.0f * x - 1.0f) * (2.0f * x - 1.0f) - 1.0f; }) },
        { "Loudness",
          graphicCurve (bands,
                        [] (float x) {
                            return x < 0.3f ? 6.0f * (1.0f - x / 0.3f) : x > 0.75f ? 4.0f * (x - 0.75f) / 0.25f : 0.0f;
                        }) },
        { "Vocal Presence",
          graphicCurve (bands,
                        [] (float x)
                        { return x < 0.15f ? -6.0f : 4.0f * std::exp (-40.0f * (x - 0.68f) * (x - 0.68f)); }) },
        { "Bass Boost", graphicCurve (bands, [] (float x) { return x < 0.35f ? 6.0f * (1.0f - x / 0.35f) : 0.0f; }) },
        { "Treble Boost", graphicCurve (bands, [] (float x) { return x > 0.6f ? 6.0f * (x - 0.6f) / 0.4f : 0.0f; }) },
        { "Mid Scoop",
          graphicCurve (bands, [] (float x) { return -6.0f * std::exp (-25.0f * (x - 0.45f) * (x - 0.45f)); }) },
        { "Telephone", graphicCurve (bands, [] (float x) { return x < 0.3f || x > 0.75f ? -12.0f : 3.0f; }) },
        { "Rumble Cut", graphicCurve (bands, [] (float x) { return x < 0.12f  ? -12.0f
                                                                   : x < 0.2f ? -4.0f
                                                                              : 0.0f; }) },
    };
}

/// Alle Presets nach Plugin-Name. Werte in der Einheit des Parameters; was fehlt, bleibt im
/// Normalzustand. Parameter-Kennungen wie in den Prozessoren (ein Test prüft jede Kennung und
/// jeden Wertebereich).
const std::map<juce::String, Presets>& table()
{
    // clang-format off
    static const std::map<juce::String, Presets> presets {
        { "FK Gain", {
            { "-6 dB", { { "gain", -6.0f } } },
            { "-12 dB", { { "gain", -12.0f } } },
            { "+6 dB", { { "gain", 6.0f } } } } },

        { "FK EQ", {
            { "Vocal Clarity", { { "hpOn", 1 }, { "hpFreq", 90 }, { "band6Freq", 280 }, { "band6Gain", -2.5f }, { "band6Q", 1.2f }, { "highMidFreq", 3500 }, { "highMidGain", 2.5f }, { "highMidQ", 0.9f }, { "highFreq", 11000 }, { "highGain", 2.0f } } },
            { "Vocal De-Mud", { { "hpOn", 1 }, { "hpFreq", 100 }, { "hpSlope", 1 }, { "band6Freq", 250 }, { "band6Gain", -4.0f }, { "band6Q", 1.4f }, { "lowMidFreq", 500 }, { "lowMidGain", -1.5f } } },
            { "Kick Punch", { { "band5Freq", 60 }, { "band5Gain", 4.0f }, { "band5Q", 1.1f }, { "lowMidFreq", 350 }, { "lowMidGain", -5.0f }, { "lowMidQ", 1.3f }, { "highMidFreq", 4000 }, { "highMidGain", 3.5f }, { "highMidQ", 1.2f } } },
            { "Snare Crack", { { "hpOn", 1 }, { "hpFreq", 90 }, { "band6Freq", 200 }, { "band6Gain", 3.0f }, { "lowMidFreq", 600 }, { "lowMidGain", -3.0f }, { "highMidFreq", 5000 }, { "highMidGain", 3.5f }, { "highFreq", 10000 }, { "highGain", 2.0f } } },
            { "Bass Definition", { { "hpOn", 1 }, { "hpFreq", 35 }, { "lowFreq", 80 }, { "lowGain", 2.5f }, { "band6Freq", 250 }, { "band6Gain", -3.0f }, { "band7Freq", 800 }, { "band7Gain", 2.5f }, { "highMidFreq", 2500 }, { "highMidGain", 1.5f } } },
            { "Electric Guitar", { { "hpOn", 1 }, { "hpFreq", 100 }, { "hpSlope", 1 }, { "lowMidFreq", 400 }, { "lowMidGain", -2.5f }, { "highMidFreq", 2800 }, { "highMidGain", 2.5f }, { "lpOn", 1 }, { "lpFreq", 9000 } } },
            { "Acoustic Guitar", { { "hpOn", 1 }, { "hpFreq", 80 }, { "band6Freq", 220 }, { "band6Gain", -3.0f }, { "highMidFreq", 5000 }, { "highMidGain", 2.0f }, { "highFreq", 12000 }, { "highGain", 3.0f } } },
            { "Piano Open", { { "band6Freq", 300 }, { "band6Gain", -2.0f }, { "highMidFreq", 3000 }, { "highMidGain", 1.5f }, { "highFreq", 10000 }, { "highGain", 2.5f } } },
            { "Drum Overheads", { { "hpOn", 1 }, { "hpFreq", 250 }, { "hpSlope", 1 }, { "lowMidFreq", 500 }, { "lowMidGain", -2.0f }, { "highFreq", 10000 }, { "highGain", 3.0f } } },
            { "Mix Air", { { "hpOn", 1 }, { "hpFreq", 30 }, { "lowFreq", 70 }, { "lowGain", 1.0f }, { "highFreq", 12000 }, { "highGain", 2.0f } } },
            { "Wide Highs", { { "highFreq", 8000 }, { "highGain", 3.0f }, { "highMode", 2 }, { "lowFreq", 120 }, { "lowGain", -3.0f }, { "lowMode", 2 } } },
            { "Telephone", { { "hpOn", 1 }, { "hpFreq", 400 }, { "hpSlope", 2 }, { "lpOn", 1 }, { "lpFreq", 3200 }, { "lpSlope", 2 }, { "band7Freq", 1500 }, { "band7Gain", 4.0f } } } } },

        { "FK Graphic EQ 10", graphicPresets (10) },
        { "FK Graphic EQ 30", graphicPresets (30) },

        { "FK Dynamic EQ", {
            { "Tame Boom", { { "band1Freq", 140 }, { "band1Q", 2.0f }, { "band1Threshold", -28 }, { "band1Range", -6 } } },
            { "De-Harsh", { { "band3On", 1 }, { "band3Freq", 3200 }, { "band3Q", 2.5f }, { "band3Threshold", -30 }, { "band3Range", -6 } } },
            { "Soft De-Ess", { { "band4On", 1 }, { "band4Freq", 7000 }, { "band4Q", 2.0f }, { "band4Threshold", -32 }, { "band4Range", -8 } } },
            { "Vocal Control", { { "band2Freq", 300 }, { "band2Q", 1.5f }, { "band2Threshold", -28 }, { "band2Range", -4 }, { "band3Freq", 3000 }, { "band3Q", 2.0f }, { "band3Threshold", -30 }, { "band3Range", -4 }, { "band4Freq", 7500 }, { "band4Threshold", -34 }, { "band4Range", -6 } } },
            { "Kick Makes Room", { { "band1Freq", 70 }, { "band1Q", 1.2f }, { "band1Threshold", -30 }, { "band1Range", -8 } } },
            { "Upward Air", { { "band4Freq", 10000 }, { "band4Q", 0.8f }, { "band4Threshold", -36 }, { "band4Range", 4 } } } } },

        { "FK Compressor", {
            { "Vocal Leveler", { { "threshold", -22 }, { "ratio", 3 }, { "attack", 8 }, { "release", 120 }, { "knee", 10 }, { "automakeup", 1 } } },
            { "Vocal Up Front", { { "threshold", -26 }, { "ratio", 5 }, { "attack", 3 }, { "release", 80 }, { "knee", 6 }, { "automakeup", 1 } } },
            { "Drum Bus Glue", { { "threshold", -16 }, { "ratio", 2 }, { "attack", 30 }, { "release", 150 }, { "knee", 8 }, { "schighpass", 90 }, { "makeup", 2 } } },
            { "Snare Punch", { { "threshold", -18 }, { "ratio", 4 }, { "attack", 25 }, { "release", 90 }, { "knee", 3 }, { "makeup", 3 } } },
            { "Kick Tight", { { "threshold", -14 }, { "ratio", 4 }, { "attack", 15 }, { "release", 60 }, { "knee", 2 }, { "makeup", 2 } } },
            { "Bass Even", { { "threshold", -20 }, { "ratio", 4 }, { "attack", 20 }, { "release", 180 }, { "knee", 8 }, { "automakeup", 1 } } },
            { "Acoustic Guitar", { { "threshold", -20 }, { "ratio", 2.5f }, { "attack", 15 }, { "release", 200 }, { "knee", 12 }, { "automakeup", 1 } } },
            { "Parallel Smash", { { "threshold", -35 }, { "ratio", 12 }, { "attack", 1 }, { "release", 60 }, { "knee", 0 }, { "makeup", 10 }, { "mix", 35 } } },
            { "Mix Bus Gentle", { { "threshold", -12 }, { "ratio", 1.5f }, { "attack", 30 }, { "release", 250 }, { "knee", 12 }, { "schighpass", 80 }, { "makeup", 1 } } },
            { "Peak Catcher", { { "threshold", -8 }, { "ratio", 10 }, { "attack", 0.5f }, { "release", 50 }, { "knee", 0 }, { "lookahead", 3 } } } } },

        { "FK Tube Compressor", {
            { "Warm Vocal", { { "threshold", -20 }, { "ratio", 3 }, { "attack", 12 }, { "release", 300 }, { "drive", 6 }, { "character", -30 }, { "output", 3 } } },
            { "Bass Glow", { { "threshold", -18 }, { "ratio", 4 }, { "attack", 25 }, { "release", 350 }, { "drive", 9 }, { "character", -50 }, { "output", 3 } } },
            { "Drum Bus Heat", { { "threshold", -16 }, { "ratio", 2.5f }, { "attack", 30 }, { "release", 200 }, { "drive", 10 }, { "character", 30 }, { "schighpass", 100 }, { "output", 2 } } },
            { "Guitar Sustain", { { "threshold", -24 }, { "ratio", 5 }, { "attack", 8 }, { "release", 500 }, { "drive", 8 }, { "character", 10 }, { "output", 5 } } },
            { "Mix Bus Silk", { { "threshold", -12 }, { "ratio", 1.5f }, { "attack", 40 }, { "release", 400 }, { "drive", 3 }, { "character", -20 }, { "schighpass", 80 }, { "output", 1 } } },
            { "Crunch Parallel", { { "threshold", -30 }, { "ratio", 8 }, { "attack", 2 }, { "release", 120 }, { "drive", 18 }, { "character", 60 }, { "output", 6 }, { "mix", 40 } } } } },

        { "FK Multiband Compressor", {
            { "Master Gentle", { { "lowThreshold", -18 }, { "lowRatio", 2 }, { "lowMidThreshold", -18 }, { "lowMidRatio", 1.8f }, { "highMidThreshold", -20 }, { "highMidRatio", 1.8f }, { "highThreshold", -22 }, { "highRatio", 2 } } },
            { "Master Loud", { { "lowThreshold", -22 }, { "lowRatio", 3 }, { "lowGain", 1 }, { "lowMidThreshold", -22 }, { "lowMidRatio", 2.5f }, { "lowMidGain", 1 }, { "highMidThreshold", -24 }, { "highMidRatio", 2.5f }, { "highMidGain", 1.5f }, { "highThreshold", -26 }, { "highRatio", 3 }, { "highGain", 2 } } },
            { "Tight Low End", { { "xover1", 150 }, { "lowThreshold", -24 }, { "lowRatio", 4 }, { "lowAttack", 20 }, { "lowRelease", 150 }, { "lowMidBypass", 1 }, { "highMidBypass", 1 }, { "highBypass", 1 } } },
            { "De-Harsh", { { "xover2", 2000 }, { "xover3", 6000 }, { "lowBypass", 1 }, { "lowMidBypass", 1 }, { "highMidThreshold", -28 }, { "highMidRatio", 4 }, { "highMidAttack", 3 }, { "highMidRelease", 80 }, { "highBypass", 1 } } },
            { "Vocal Control", { { "xover1", 200 }, { "xover2", 1500 }, { "xover3", 6000 }, { "lowThreshold", -26 }, { "lowRatio", 3 }, { "lowMidThreshold", -22 }, { "lowMidRatio", 2.5f }, { "highMidThreshold", -24 }, { "highMidRatio", 3 }, { "highThreshold", -30 }, { "highRatio", 4 }, { "highAttack", 1 } } },
            { "Drum Bus", { { "xover1", 100 }, { "xover2", 800 }, { "xover3", 5000 }, { "lowThreshold", -20 }, { "lowRatio", 4 }, { "lowAttack", 30 }, { "lowGain", 1.5f }, { "lowMidThreshold", -20 }, { "lowMidRatio", 2.5f }, { "highMidThreshold", -22 }, { "highMidRatio", 3 }, { "highMidAttack", 15 }, { "highThreshold", -24 }, { "highRatio", 2 }, { "highGain", 1 } } },
            { "Bass Guitar", { { "xover1", 90 }, { "xover2", 400 }, { "xover3", 2500 }, { "lowThreshold", -24 }, { "lowRatio", 5 }, { "lowMidThreshold", -22 }, { "lowMidRatio", 3 }, { "highMidThreshold", -20 }, { "highMidRatio", 2 }, { "highBypass", 1 } } } } },

        { "FK Limiter", {
            { "Master Transparent", { { "input", 3 }, { "ceiling", -1.0f }, { "release", 200 }, { "autorelease", 1 } } },
            { "Master Loud", { { "input", 7 }, { "ceiling", -1.0f }, { "release", 80 }, { "autorelease", 1 } } },
            { "Streaming -1 dBTP", { { "input", 4 }, { "ceiling", -1.0f }, { "release", 150 }, { "autorelease", 1 }, { "truepeak", 1 } } },
            { "Drum Bus Brick", { { "input", 5 }, { "ceiling", -0.5f }, { "release", 40 }, { "truepeak", 0 } } },
            { "Safety", { { "input", 0 }, { "ceiling", -0.3f }, { "release", 100 } } } } },

        { "FK Clipper", {
            { "Drum Peaks Hard", { { "input", 4 }, { "ceiling", -1 }, { "softness", 0 } } },
            { "Drum Peaks Soft", { { "input", 4 }, { "ceiling", -1 }, { "softness", 50 } } },
            { "Snare Shave", { { "input", 6 }, { "ceiling", -3 }, { "softness", 20 }, { "output", 2 } } },
            { "Master Shave", { { "input", 2 }, { "ceiling", -0.5f }, { "softness", 35 }, { "oversampling", 3 } } },
            { "Loud and Dirty", { { "input", 12 }, { "ceiling", -2 }, { "softness", 70 }, { "output", -2 } } } } },

        { "FK Mass", {
            { "Subtle", { { "amount", 15 } } },
            { "Vocal Body", { { "amount", 35 } } },
            { "Drum Room Size", { { "amount", 60 }, { "output", -2 } } },
            { "Wall of Sound", { { "amount", 85 }, { "output", -4 } } } } },

        { "FK Distortion", {
            { "Warm Tube", { { "shape", 2 }, { "drive", 10 }, { "tone", 6000 }, { "output", -4 } } },
            { "Soft Overdrive", { { "shape", 0 }, { "drive", 18 }, { "tone", 5000 }, { "output", -8 } } },
            { "Hard Fuzz", { { "shape", 1 }, { "drive", 32 }, { "tone", 4000 }, { "output", -14 } } },
            { "Bass Grit", { { "shape", 2 }, { "drive", 16 }, { "tone", 2500 }, { "output", -6 }, { "mix", 50 } } },
            { "Vocal Edge", { { "shape", 0 }, { "drive", 12 }, { "tone", 9000 }, { "output", -5 }, { "mix", 30 } } },
            { "Lo-Fi Radio", { { "shape", 1 }, { "drive", 24 }, { "tone", 2000 }, { "output", -10 } } } } },

        { "FK Gate", {
            { "Kick", { { "threshold", -30 }, { "range", -60 }, { "attack", 0.1f }, { "hold", 40 }, { "release", 80 }, { "hysteresis", 4 } } },
            { "Snare", { { "threshold", -28 }, { "range", -40 }, { "attack", 0.1f }, { "hold", 60 }, { "release", 120 }, { "hysteresis", 4 } } },
            { "Toms", { { "threshold", -32 }, { "range", -50 }, { "attack", 0.3f }, { "hold", 120 }, { "release", 250 }, { "hysteresis", 5 } } },
            { "Vocal Noise", { { "threshold", -50 }, { "range", -20 }, { "attack", 2 }, { "hold", 150 }, { "release", 300 }, { "hysteresis", 6 } } },
            { "Guitar Amp Hum", { { "threshold", -45 }, { "range", -40 }, { "attack", 1 }, { "hold", 80 }, { "release", 200 }, { "hysteresis", 6 } } },
            { "Gated Reverb", { { "threshold", -24 }, { "range", -80 }, { "attack", 0.1f }, { "hold", 180 }, { "release", 20 }, { "hysteresis", 3 } } } } },

        { "FK Expander", {
            { "Vocal Breaths", { { "threshold", -42 }, { "ratio", 2 }, { "range", 12 }, { "attack", 3 }, { "release", 200 } } },
            { "Room Tightener", { { "threshold", -30 }, { "ratio", 2.5f }, { "range", 18 }, { "attack", 1 }, { "release", 150 } } },
            { "Noise Floor", { { "threshold", -55 }, { "ratio", 3 }, { "range", 30 }, { "attack", 5 }, { "release", 400 } } },
            { "Drum Bleed", { { "threshold", -32 }, { "ratio", 4 }, { "range", 24 }, { "attack", 0.5f }, { "release", 120 } } } } },

        { "FK De-Esser", {
            { "Female Vocal", { { "frequency", 7500 }, { "threshold", -30 }, { "range", 8 } } },
            { "Male Vocal", { { "frequency", 5500 }, { "threshold", -30 }, { "range", 8 } } },
            { "Gentle", { { "frequency", 6500 }, { "threshold", -24 }, { "range", 4 } } },
            { "Strong", { { "frequency", 6500 }, { "threshold", -36 }, { "range", 14 } } },
            { "Cymbal Tamer", { { "frequency", 9000 }, { "threshold", -28 }, { "range", 6 } } } } },

        { "FK Transient Shaper", {
            { "More Punch", { { "attack", 40 } } },
            { "Snappy Drums", { { "attack", 60 }, { "sustain", -30 } } },
            { "Tight Room", { { "sustain", -60 } } },
            { "Soften Attack", { { "attack", -50 } } },
            { "Big Room", { { "attack", -10 }, { "sustain", 60 }, { "output", -2 } } },
            { "Pluck Emphasis", { { "attack", 35 }, { "sustain", -15 } } } } },

        { "FK Channel Strip", {
            { "Vocal", { { "eqHpOn", 1 }, { "eqHpFreq", 90 }, { "eqLowMidFreq", 300 }, { "eqLowMidGain", -2.5f }, { "eqHighMidFreq", 3500 }, { "eqHighMidGain", 2 }, { "eqHighFreq", 10000 }, { "eqHighGain", 2 }, { "compThreshold", -22 }, { "compRatio", 3 }, { "compMakeup", 3 } } },
            { "Kick", { { "gateOn", 1 }, { "gateThreshold", -35 }, { "gateRelease", 80 }, { "eqLowFreq", 60 }, { "eqLowGain", 4 }, { "eqLowMidFreq", 350 }, { "eqLowMidGain", -5 }, { "eqHighMidFreq", 4000 }, { "eqHighMidGain", 3 }, { "compThreshold", -14 }, { "compRatio", 4 }, { "compAttack", 15 }, { "compRelease", 60 } } },
            { "Snare", { { "gateOn", 1 }, { "gateThreshold", -32 }, { "eqHpOn", 1 }, { "eqHpFreq", 90 }, { "eqLowFreq", 200 }, { "eqLowGain", 3 }, { "eqHighMidFreq", 5000 }, { "eqHighMidGain", 3 }, { "compThreshold", -18 }, { "compRatio", 4 }, { "compAttack", 25 }, { "compMakeup", 2 } } },
            { "Bass", { { "eqHpOn", 1 }, { "eqHpFreq", 35 }, { "eqLowFreq", 80 }, { "eqLowGain", 2 }, { "eqLowMidFreq", 250 }, { "eqLowMidGain", -3 }, { "eqHighMidFreq", 900 }, { "eqHighMidGain", 2 }, { "compThreshold", -20 }, { "compRatio", 4 }, { "compAttack", 20 }, { "compRelease", 180 }, { "satOn", 1 }, { "satDrive", 6 } } },
            { "Electric Guitar", { { "eqHpOn", 1 }, { "eqHpFreq", 100 }, { "eqLowMidFreq", 400 }, { "eqLowMidGain", -2 }, { "eqHighMidFreq", 2800 }, { "eqHighMidGain", 2.5f }, { "compThreshold", -16 }, { "compRatio", 2 } } },
            { "Acoustic Guitar", { { "eqHpOn", 1 }, { "eqHpFreq", 80 }, { "eqLowMidFreq", 220 }, { "eqLowMidGain", -3 }, { "eqHighFreq", 10000 }, { "eqHighGain", 3 }, { "compThreshold", -20 }, { "compRatio", 2.5f }, { "compMakeup", 2 } } },
            { "Drum Bus", { { "eqLowFreq", 70 }, { "eqLowGain", 2 }, { "eqHighFreq", 9000 }, { "eqHighGain", 2 }, { "compThreshold", -16 }, { "compRatio", 2 }, { "compAttack", 30 }, { "compRelease", 150 }, { "satOn", 1 }, { "satDrive", 5 }, { "limOn", 1 }, { "limCeiling", -1 } } } } },

        { "FK Tape", {
            { "Gentle Glue", { { "drive", 4 }, { "bias", 20 }, { "bump", 1 } } },
            { "Warm Master", { { "drive", 6 }, { "bias", 30 }, { "bump", 2 }, { "tone", 14000 } } },
            { "Drum Saturation", { { "drive", 12 }, { "bias", 25 }, { "bump", 3 }, { "output", -3 } } },
            { "Bass Thickener", { { "drive", 10 }, { "bias", 40 }, { "bump", 4 }, { "tone", 9000 }, { "output", -2 } } },
            { "Old Cassette", { { "drive", 16 }, { "bias", 60 }, { "bump", 1 }, { "tone", 6000 }, { "output", -4 } } },
            { "Parallel Drive", { { "drive", 20 }, { "bias", 30 }, { "bump", 2 }, { "output", -6 }, { "mix", 35 } } } } },

        { "FK Bitcrusher", {
            { "12 Bit Sampler", { { "bits", 12 }, { "rate", 26000 } } },
            { "8 Bit Console", { { "bits", 8 }, { "rate", 11000 } } },
            { "Lo-Fi Drums", { { "bits", 10 }, { "rate", 16000 }, { "mix", 60 } } },
            { "Telephone Line", { { "bits", 12 }, { "rate", 7000 } } },
            { "Destroyed", { { "bits", 4 }, { "rate", 3000 } } },
            { "Subtle Grit", { { "bits", 14 }, { "rate", 32000 }, { "mix", 40 } } } } },

        { "FK Delay", {
            { "Quarter Note", { { "note", 8 }, { "feedback", 30 }, { "mix", 25 } } },
            { "Dotted Eighth", { { "note", 6 }, { "feedback", 40 }, { "mix", 28 } } },
            { "Ping Pong Eighth", { { "note", 5 }, { "pingpong", 1 }, { "feedback", 45 }, { "mix", 30 } } },
            { "Slapback", { { "sync", 0 }, { "time", 110 }, { "feedback", 5 }, { "highcut", 5000 }, { "mix", 30 } } },
            { "Vocal Throw", { { "note", 8 }, { "feedback", 50 }, { "lowcut", 300 }, { "highcut", 4000 }, { "ducking", 60 }, { "mix", 35 } } },
            { "Wide Doubler", { { "sync", 0 }, { "time", 25 }, { "rtime", 140 }, { "feedback", 0 }, { "moddepth", 20 }, { "modrate", 0.4f }, { "mix", 40 } } },
            { "Dub Echo", { { "note", 6 }, { "feedback", 70 }, { "lowcut", 250 }, { "highcut", 2500 }, { "mix", 40 } } },
            { "Chorus Echo", { { "note", 5 }, { "feedback", 35 }, { "moddepth", 50 }, { "modrate", 0.8f }, { "mix", 30 } } },
            { "Ambient Wash", { { "note", 9 }, { "pingpong", 1 }, { "feedback", 75 }, { "highcut", 3500 }, { "moddepth", 30 }, { "mix", 45 } } } } },

        { "FK Tube Delay", {
            { "Tape Slap", { { "sync", 0 }, { "time", 120 }, { "feedback", 15 }, { "drive", 8 }, { "tone", 4000 }, { "mix", 30 } } },
            { "Warm Quarter", { { "note", 8 }, { "feedback", 40 }, { "drive", 8 }, { "tone", 3000 }, { "mix", 28 } } },
            { "Dotted Tape", { { "note", 6 }, { "feedback", 50 }, { "drive", 10 }, { "tone", 3500 }, { "wowflutter", 35 }, { "mix", 30 } } },
            { "Dub Feedback", { { "note", 6 }, { "feedback", 95 }, { "drive", 14 }, { "tone", 2200 }, { "wowflutter", 30 }, { "mix", 40 } } },
            { "Worn Machine", { { "note", 5 }, { "feedback", 45 }, { "drive", 12 }, { "tone", 2000 }, { "wowflutter", 80 }, { "mix", 35 } } },
            { "Guitar Solo", { { "note", 8 }, { "feedback", 35 }, { "drive", 6 }, { "tone", 4500 }, { "wowflutter", 15 }, { "mix", 22 } } } } },

        { "FK Convolution Reverb", {
            { "Send 100 %", { { "mix", 100 } } },
            { "Dark", { { "highcut", 5000 }, { "lowcut", 150 } } },
            { "Vocal", { { "predelay", 30 }, { "lowcut", 200 }, { "highcut", 9000 }, { "mix", 22 } } },
            { "Drums", { { "predelay", 5 }, { "lowcut", 120 }, { "mix", 18 } } } } },

        { "FK Chorus", {
            { "Classic", { { "rate", 0.8f }, { "depth", 40 }, { "delay", 12 }, { "mix", 50 } } },
            { "Wide Pad", { { "rate", 0.3f }, { "depth", 60 }, { "delay", 18 }, { "width", 100 }, { "mix", 50 } } },
            { "Clean Guitar", { { "rate", 1.2f }, { "depth", 35 }, { "delay", 9 }, { "mix", 40 } } },
            { "Bass Shimmer", { { "rate", 0.6f }, { "depth", 25 }, { "delay", 8 }, { "width", 60 }, { "mix", 30 } } },
            { "Vocal Thickener", { { "rate", 0.4f }, { "depth", 20 }, { "delay", 22 }, { "mix", 30 } } },
            { "Seasick", { { "rate", 4.0f }, { "depth", 80 }, { "delay", 10 }, { "mix", 50 } } } } },

        { "FK Flanger", {
            { "Jet", { { "rate", 0.15f }, { "depth", 90 }, { "delay", 1.5f }, { "feedback", 75 }, { "mix", 50 } } },
            { "Slow Sweep", { { "rate", 0.1f }, { "depth", 70 }, { "delay", 3 }, { "feedback", 50 }, { "mix", 50 } } },
            { "Metallic", { { "rate", 0.5f }, { "depth", 50 }, { "delay", 0.8f }, { "feedback", 85 }, { "mix", 50 } } },
            { "Hollow", { { "rate", 0.3f }, { "depth", 60 }, { "delay", 2.5f }, { "feedback", -70 }, { "mix", 50 } } },
            { "Subtle Motion", { { "rate", 0.25f }, { "depth", 40 }, { "delay", 4 }, { "feedback", 20 }, { "width", 80 }, { "mix", 30 } } } } },

        { "FK Phaser", {
            { "Classic Four Stage", { { "stages", 0 }, { "rate", 0.5f }, { "depth", 70 }, { "centre", 800 }, { "feedback", 30 } } },
            { "Slow Deep", { { "stages", 2 }, { "rate", 0.12f }, { "depth", 90 }, { "centre", 600 }, { "feedback", 60 } } },
            { "Funk Guitar", { { "stages", 0 }, { "rate", 1.8f }, { "depth", 60 }, { "centre", 1200 }, { "feedback", 40 } } },
            { "Electric Piano", { { "stages", 1 }, { "rate", 0.8f }, { "depth", 55 }, { "centre", 900 }, { "feedback", 25 }, { "width", 80 } } },
            { "Space", { { "stages", 3 }, { "rate", 0.2f }, { "depth", 85 }, { "centre", 1500 }, { "feedback", 75 }, { "width", 100 } } } } },

        { "FK Tremolo", {
            { "Vintage Amp", { { "rate", 5.5f }, { "depth", 55 }, { "shape", 0 } } },
            { "Slow Swell", { { "rate", 1.5f }, { "depth", 70 }, { "shape", 1 } } },
            { "Chopper Eighths", { { "sync", 1 }, { "note", 5 }, { "depth", 100 }, { "shape", 2 } } },
            { "Chopper Sixteenths", { { "sync", 1 }, { "note", 2 }, { "depth", 100 }, { "shape", 2 } } },
            { "Auto Pan", { { "rate", 0.8f }, { "depth", 80 }, { "pan", 100 } } },
            { "Synced Pan", { { "sync", 1 }, { "note", 8 }, { "depth", 100 }, { "pan", 100 }, { "shape", 1 } } } } },

        { "FK Rotary", {
            { "Chorale", { { "speed", 1 }, { "drive", 4 }, { "depth", 70 } } },
            { "Tremolo", { { "speed", 2 }, { "drive", 6 }, { "depth", 75 } } },
            { "Growl", { { "speed", 2 }, { "drive", 18 }, { "depth", 80 }, { "balance", 60 } } },
            { "Guitar Swirl", { { "speed", 1 }, { "drive", 8 }, { "depth", 60 }, { "balance", 70 }, { "mix", 70 } } },
            { "Brake", { { "speed", 0 }, { "drive", 10 }, { "depth", 50 } } } } },

        { "FK Pitch Shifter", {
            { "Octave Up", { { "semitones", 12 }, { "mix", 50 } } },
            { "Octave Down", { { "semitones", -12 }, { "mix", 50 } } },
            { "Fifth Up", { { "semitones", 7 }, { "mix", 40 } } },
            { "Detune Doubler", { { "cents", 12 }, { "grain", 40 }, { "mix", 50 } } },
            { "Low Voice", { { "semitones", -4 } } },
            { "Shimmer", { { "semitones", 12 }, { "feedback", 60 }, { "grain", 80 }, { "mix", 35 } } } } },

        { "FK Auto Filter", {
            { "Auto Wah", { { "type", 1 }, { "cutoff", 500 }, { "resonance", 70 }, { "envelope", 3 } } },
            { "Slow Sweep", { { "type", 0 }, { "cutoff", 800 }, { "resonance", 50 }, { "rate", 0.15f }, { "lfodepth", 3 } } },
            { "Synced Wobble", { { "type", 0 }, { "cutoff", 400 }, { "resonance", 60 }, { "sync", 1 }, { "note", 5 }, { "lfodepth", 3 } } },
            { "Rising Highpass", { { "type", 2 }, { "cutoff", 200 }, { "resonance", 40 }, { "rate", 0.1f }, { "lfodepth", 4 } } },
            { "Stereo Filter Motion", { { "type", 1 }, { "cutoff", 1200 }, { "resonance", 45 }, { "rate", 0.4f }, { "lfodepth", 2 }, { "width", 100 } } },
            { "Dark Lowpass", { { "type", 0 }, { "cutoff", 600 }, { "resonance", 20 } } } } },

        { "FK Stereo Enhancer", {
            { "Wider", { { "width", 140 } } },
            { "Wide with Mono Bass", { { "width", 150 }, { "bassmono", 120 } } },
            { "Mono Check", { { "width", 0 } } },
            { "Narrow", { { "width", 60 } } },
            { "Enhance Mono Source", { { "width", 100 }, { "enhance", 50 } } },
            { "Big Master", { { "width", 125 }, { "bassmono", 100 }, { "enhance", 15 }, { "output", -1 } } } } },

        { "FK Tuner", {
            { "A = 432 Hz", { { "reference", 432 } } },
            { "A = 442 Hz", { { "reference", 442 } } },
            { "Silent Tuning", { { "mute", 1 } } } } },

        { "FK Test Generator", {
            { "1 kHz at -18 dB", { { "type", 0 }, { "frequency", 1000 }, { "level", -18 } } },
            { "440 Hz Tuning Tone", { { "type", 0 }, { "frequency", 440 }, { "level", -18 } } },
            { "100 Hz Sub Check", { { "type", 0 }, { "frequency", 100 }, { "level", -18 } } },
            { "Pink Noise -20 dB", { { "type", 2 }, { "level", -20 } } },
            { "White Noise -20 dB", { { "type", 1 }, { "level", -20 } } },
            { "Sweep 20 s", { { "type", 3 }, { "sweep", 20 }, { "level", -18 } } } } },

        { "FK Synth", {
            { "Warm Pad", { { "osc1Wave", 1 }, { "osc2Wave", 1 }, { "osc2Detune", 12 }, { "cutoff", 900 }, { "resonance", 0.15f }, { "filterEnvAmount", 1.5f }, { "ampAttack", 600 }, { "ampDecay", 800 }, { "ampSustain", 0.8f }, { "ampRelease", 1500 }, { "filterAttack", 900 }, { "filterDecay", 1500 }, { "filterSustain", 0.5f } } },
            { "Pluck", { { "osc1Wave", 1 }, { "osc2Wave", 2 }, { "osc2Detune", 5 }, { "cutoff", 600 }, { "resonance", 0.3f }, { "filterEnvAmount", 3.5f }, { "ampAttack", 1 }, { "ampDecay", 350 }, { "ampSustain", 0.0f }, { "ampRelease", 250 }, { "filterAttack", 1 }, { "filterDecay", 200 }, { "filterSustain", 0.0f } } },
            { "Deep Bass", { { "osc1Wave", 2 }, { "osc2Wave", 1 }, { "osc2Detune", -4 }, { "oscMix", 0.4f }, { "cutoff", 350 }, { "resonance", 0.25f }, { "filterEnvAmount", 2.0f }, { "ampAttack", 2 }, { "ampDecay", 250 }, { "ampSustain", 0.7f }, { "ampRelease", 120 }, { "filterDecay", 180 }, { "filterSustain", 0.2f } } },
            { "Saw Lead", { { "osc1Wave", 1 }, { "osc2Wave", 1 }, { "osc2Detune", 9 }, { "cutoff", 4500 }, { "resonance", 0.3f }, { "filterEnvAmount", 1.0f }, { "ampAttack", 5 }, { "ampSustain", 0.9f }, { "ampRelease", 180 } } },
            { "Square Lead", { { "osc1Wave", 2 }, { "osc2Wave", 2 }, { "osc2Detune", 6 }, { "cutoff", 3000 }, { "resonance", 0.35f }, { "ampSustain", 0.9f }, { "ampRelease", 150 } } },
            { "Soft Keys", { { "osc1Wave", 3 }, { "osc2Wave", 0 }, { "osc2Detune", 3 }, { "cutoff", 2500 }, { "resonance", 0.1f }, { "filterEnvAmount", 1.0f }, { "ampAttack", 3 }, { "ampDecay", 900 }, { "ampSustain", 0.35f }, { "ampRelease", 500 } } },
            { "Sine Sub", { { "osc1Wave", 0 }, { "osc2Wave", 0 }, { "osc2Detune", 0 }, { "cutoff", 2000 }, { "filterEnvAmount", 0.0f }, { "ampAttack", 3 }, { "ampSustain", 1.0f }, { "ampRelease", 100 } } },
            { "Slow Strings", { { "osc1Wave", 1 }, { "osc2Wave", 1 }, { "osc2Detune", 15 }, { "cutoff", 2200 }, { "resonance", 0.1f }, { "filterEnvAmount", 0.8f }, { "ampAttack", 350 }, { "ampSustain", 0.9f }, { "ampRelease", 900 } } } } },

        { "FK Transpose", {
            { "Octave Up", { { "semitones", 12 } } },
            { "Octave Down", { { "semitones", -12 } } },
            { "Fifth Up", { { "semitones", 7 } } },
            { "Softer", { { "velocity", -20 } } },
            { "Harder", { { "velocity", 20 } } } } },

        { "FK Chord", {
            { "Minor", { { "chord", 1 } } },
            { "Major Seventh", { { "chord", 3 } } },
            { "Minor Seventh", { { "chord", 4 } } },
            { "Power Chord", { { "chord", 6 } } },
            { "Octaves", { { "chord", 7 } } } } },

        { "FK Arpeggiator", {
            { "Sixteenths Up", { { "rate", 3 }, { "mode", 0 }, { "octaves", 1 }, { "gate", 50 } } },
            { "Two Octaves Up and Down", { { "rate", 3 }, { "mode", 2 }, { "octaves", 2 }, { "gate", 60 } } },
            { "Eighths Staccato", { { "rate", 1 }, { "mode", 0 }, { "octaves", 1 }, { "gate", 25 } } },
            { "Triplet Cascade", { { "rate", 4 }, { "mode", 1 }, { "octaves", 3 }, { "gate", 70 } } },
            { "Random Sparkle", { { "rate", 5 }, { "mode", 3 }, { "octaves", 3 }, { "gate", 40 } } },
            { "As Played Legato", { { "rate", 1 }, { "mode", 4 }, { "octaves", 1 }, { "gate", 95 } } } } },
    };
    // clang-format on
    return presets;
}
} // namespace

std::vector<FactoryPreset> factoryPresetsFor (const juce::String& pluginName)
{
    const auto found = table().find (pluginName);
    return found != table().end() ? found->second : Presets {};
}

} // namespace fk::plugins
