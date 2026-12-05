#pragma once

#include "fk/dsp/delay/FractionalDelayLine.h"
#include "fk/dsp/filters/OnePole.h"

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace fk::dsp::reverb
{

/// Algorithmischer Hall mit Raumprofilen, stereo.
///
/// Ein Raum klingt in zwei Phasen: Zuerst kommen einzelne frühe Reflexionen von den nächsten
/// Wänden (sie sagen dem Ohr, wie groß der Raum ist und wo man steht), danach verdichten sich
/// die Reflexionen zum Nachhall. Beide Phasen werden getrennt erzeugt:
///
/// - Frühe Reflexionen: eine Verzögerungsleitung je Kanal mit bis zu 16 Abgriffen. Zeiten, Pegel
///   und Richtung der Abgriffe gehören zum Profil (kleiner Raum: dicht und kurz; Kirche: weit
///   auseinander und spät; Platte: keine).
/// - Nachhall: ein Feedback Delay Network mit 16 Leitungen (FdnReverb erklärt das Prinzip mit 8).
///   Gemischt wird mit einer Hadamard-Matrix: jede Leitung speist jede, die Echodichte wächst
///   schneller als bei Householder. Die Leitungslängen sind Primzahlen im Bereich des Profils,
///   damit sich die Umläufe nicht zu einem Raster ordnen.
/// - Abklingen je Frequenzbereich: Je Leitung wird der Bass (unter 250 Hz) getrennt gedämpft
///   (Bass Decay als Faktor auf die Nachhallzeit) und ein Tiefpass lässt die Höhen schneller
///   verklingen (Damping).
/// - Eingang stereo: Links und rechts laufen durch eigene Allpässe (Diffusion) in verschiedene
///   Leitungen. Eine Quelle links klingt im Hall links an.
/// - Vier Leitungen werden mit verschiedenen langsamen Schwingungen moduliert (gegen Metallklang).
/// - Freeze hält den Nachhall endlos (keine Dämpfung, kein neuer Eingang).
/// - Ducking senkt den Hall, solange das Eingangssignal laut ist: Der Hall füllt die Pausen.
///
/// Gibt nur den Hallanteil aus; das Mischen macht das Plugin.
/// Echtzeit: prepare() allokiert, alles andere nicht.
class RoomReverb final
{
public:
    enum class Profile
    {
        room,
        chamber,
        hall,
        cathedral,
        plate,
        ambience
    };

    struct Settings
    {
        Profile profile = Profile::hall;
        float preDelayMs = 20.0f;
        float decaySeconds = 2.0f;  ///< RT60 der Mitten, 0,2 bis 30 s
        float size = 1.0f;          ///< Faktor auf Leitungslängen und Reflexionszeiten, 0,5 bis 1,5
        float dampingHz = 8000.0f;  ///< Tiefpass in der Schleife
        float bassDecay = 1.0f;     ///< Nachhallzeit unter 250 Hz als Faktor, 0,5 bis 2
        float lowCutHz = 80.0f;     ///< Hochpass am Eingang
        float highCutHz = 20000.0f; ///< Tiefpass am Ausgang
        float diffusion = 0.7f;
        float modulation = 0.3f;
        float width = 1.0f;
        float earlyLevel = 0.5f; ///< 0 = nur Nachhall, 0,5 = beides, 1 = nur frühe Reflexionen
        float ducking = 0.0f;    ///< 0 bis 1
        bool freeze = false;

        [[nodiscard]] bool operator== (const Settings&) const = default;
    };

    static constexpr std::size_t numLines = 16;
    static constexpr std::size_t maxEarlyTaps = 16;

    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const Settings& settings) noexcept;

    /// Liest inLeft/inRight, schreibt den Hallanteil nach outLeft/outRight (gleiche Länge, dürfen
    /// nicht mit den Eingängen überlappen).
    void process (std::span<const float> inLeft,
                  std::span<const float> inRight,
                  std::span<float> outLeft,
                  std::span<float> outRight) noexcept;

private:
    struct Allpass
    {
        std::vector<float> buffer;
        std::size_t length = 1;
        std::size_t index = 0;
        void prepare (std::size_t maxSamples);
        void setLength (std::size_t samples) noexcept;
        void reset() noexcept;
        [[nodiscard]] float processSample (float input, float gain) noexcept;
    };

    struct EarlyTap
    {
        float delaySamples = 1.0f;
        float gainLeft = 0.0f;
        float gainRight = 0.0f;
        bool fromRight = false;
    };

    /// Eine langsame Sinusschwingung als sich drehender Zeiger (kein sin() je Sample).
    struct Lfo
    {
        float x = 1.0f;
        float y = 0.0f;
        float cosStep = 1.0f;
        float sinStep = 0.0f;
    };

    void updateStructure() noexcept;
    void updateDecay() noexcept;

    static constexpr std::size_t numDiffusers = 4;
    static constexpr std::size_t numModulated = 4;

    double sampleRate = 48000.0;
    Settings current;
    bool prepared = false;

    std::array<delay::FractionalDelayLine, 2> preDelays;
    float preDelaySamples = 1.0f;
    std::array<filters::OnePole, 2> lowCuts;
    std::array<filters::OnePole, 2> highCuts;
    std::array<std::array<Allpass, numDiffusers>, 2> diffusers;
    float diffusionGain = 0.5f;

    std::array<delay::FractionalDelayLine, 2> earlyLines;
    std::array<EarlyTap, maxEarlyTaps> earlyTaps;
    std::size_t earlyTapCount = 0;
    float earlyGain = 1.0f;
    float lateGain = 1.0f;

    std::array<delay::FractionalDelayLine, numLines> lines;
    std::array<float, numLines> lineLengths {};
    std::array<float, numLines> midGains {};
    std::array<float, numLines> lowGains {};
    std::array<filters::OnePole, numLines> bassSplit;
    std::array<filters::OnePole, numLines> damping;
    std::array<Lfo, numModulated> lfos;
    float modulationDepthSamples = 0.0f;

    float duckEnvelope = 0.0f;
    float duckAttack = 0.0f;
    float duckRelease = 0.0f;
};

} // namespace fk::dsp::reverb
