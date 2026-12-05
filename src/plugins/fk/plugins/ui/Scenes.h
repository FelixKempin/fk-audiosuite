#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <functional>
#include <memory>

namespace fk::plugins::ui
{

/// Spitzenpegel für eine Anzeige: Der Audio-Thread meldet jeden Block, die Oberfläche holt den
/// höchsten Wert seit dem letzten Lesen ab. Ohne Sperren, ohne Speicher.
class LevelProbe final
{
public:
    void push (const juce::AudioBuffer<float>& buffer) noexcept;
    /// Höchster Pegel seit dem letzten Aufruf in dB (mindestens -100), setzt zurück.
    [[nodiscard]] float readDb() noexcept;

private:
    std::atomic<float> peak { 0.0f };
};

/// Eine Szene, die zeigt, was ein Plugin tut, und sich mit der Maus bedienen lässt: Ziehen
/// waagerecht und senkrecht stellt je einen Parameter (welche, sagt die Szene je Stelle).
/// Gezeichnet wird 30-mal pro Sekunde; Zeichnen und Zuordnung kommen als Funktionen, damit jede
/// Grafik nur aus ihrer Zeichenroutine besteht (Fabriken unten).
class ParamScene final : public juce::Component, private juce::Timer
{
public:
    using Parameter = juce::RangedAudioParameter;

    /// Die Parameter unter der Maus: waagerecht (x) und senkrecht (y), je auch nullptr.
    struct Axes
    {
        Parameter* x = nullptr;
        Parameter* y = nullptr;
    };

    struct Config
    {
        /// Zeichnet in die Fläche plot (ohne Rand). seconds läuft seit dem Öffnen (für Bewegung).
        std::function<void (juce::Graphics& g, juce::Rectangle<float> plot, double seconds)> paint;
        /// Welche Parameter das Ziehen an dieser Stelle stellt; proportion 0..1 von links und von oben.
        std::function<Axes (juce::Point<float> proportion)> axes;
        /// Einmal je Bild vor dem Zeichnen (z. B. Pegel abholen).
        std::function<void()> tick;
        juce::String hint; ///< kleine Zeile unten rechts: was Ziehen bewirkt
    };

    explicit ParamScene (Config config);
    ~ParamScene() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseDoubleClick (const juce::MouseEvent& event) override;

private:
    void timerCallback() override;
    [[nodiscard]] juce::Rectangle<float> plotArea() const;
    [[nodiscard]] juce::Point<float> proportionAt (juce::Point<float> position) const;

    Config config;
    Axes dragged;
    float startX = 0.0f; ///< Reglerstellung (0..1) beim Griff
    float startY = 0.0f;
    double startedAt = 0.0;
};

// Fabriken. ids sind Parameter-Kennungen; fehlt ein Parameter, bleibt sein Teil der Grafik stehen.

/// Pegelverlauf der letzten Sekunden mit Schwelle und Regelung (Limiter, Gate, De-Esser, Mass).
/// readChangeDb: aktuelle Pegeländerung in dB, negativ = abgesenkt, positiv = angehoben.
struct LevelHistoryOptions
{
    std::function<float()> readLevelDb;
    std::function<float()> readChangeDb;
    juce::String lineId;    ///< Parameter in dB, als ziehbare Linie (Schwelle, Ceiling); leer = keine
    juce::String lineLabel; ///< z. B. "Threshold"
    juce::String amountId;  ///< statt einer Linie: Parameter, den senkrechtes Ziehen stellt (Mass)
    float minDb = -60.0f;
};
[[nodiscard]] std::unique_ptr<juce::Component> makeLevelHistoryScene (juce::AudioProcessorValueTreeState& state,
                                                                      LevelHistoryOptions options);

/// Echos über der Zeit: links oben, rechts unten, jedes leiser als das vorige.
struct EchoOptions
{
    std::function<float()> readDelaySeconds;
    juce::String timeId;       ///< freie Zeit in ms (waagerecht ziehen, wenn nicht synchron)
    juce::String syncId;       ///< Schalter Tempo-Sync; leer = nie synchron
    juce::String noteId;       ///< Notenwert bei Sync (waagerecht ziehen)
    juce::String feedbackId;   ///< Prozent
    juce::String pingPongId;   ///< leer = kein Ping-Pong
    juce::String rightRatioId; ///< rechte Zeit in Prozent der linken; leer = gleich
    juce::String mixId;
};
[[nodiscard]] std::unique_ptr<juce::Component> makeEchoScene (juce::AudioProcessorValueTreeState& state,
                                                              EchoOptions options);

/// Nachhall: Vorverzögerung, erste Reflexionen und Ausklingen bis -60 dB, Höhen klingen schneller ab.
struct DecayOptions
{
    juce::String preDelayId; ///< ms
    juce::String decayId;    ///< s; leer = feste Darstellung (Faltungshall)
    juce::String dampingId;  ///< Hz; leer = keine Höhenkurve
    juce::String earlyId;    ///< Prozent; leer = keine Reflexionen
    juce::String mixId;
};
[[nodiscard]] std::unique_ptr<juce::Component> makeDecayScene (juce::AudioProcessorValueTreeState& state,
                                                               DecayOptions options);

/// Modulation: die Bewegung des LFO für links und rechts mit laufendem Punkt.
struct LfoOptions
{
    std::function<float()> readRateHz; ///< tatsächliche Rate (auch bei Tempo-Sync)
    juce::String rateId;               ///< waagerecht ziehen; leer = nicht ziehbar
    juce::String depthId;              ///< Prozent, senkrecht ziehen
    juce::String shapeId;              ///< Auswahl Sine, Triangle, Square; leer = Sinus
    juce::String widthId;              ///< Prozent: Versatz zwischen links und rechts; leer = keiner
    juce::String label;                ///< was sich bewegt, z. B. "Delay time"
};
[[nodiscard]] std::unique_ptr<juce::Component> makeLfoScene (juce::AudioProcessorValueTreeState& state,
                                                             LfoOptions options);

/// Filterkurve (Auto Filter): Kennlinie aus Typ, Frequenz und Resonanz, dazu der Bereich, den die
/// Modulation überstreicht.
struct FilterOptions
{
    juce::String typeId; ///< Auswahl Low-pass, Band-pass, High-pass
    juce::String cutoffId;
    juce::String resonanceId; ///< Prozent
    juce::String sweepId;     ///< Oktaven der Modulation; leer = keine
};
[[nodiscard]] std::unique_ptr<juce::Component> makeFilterScene (juce::AudioProcessorValueTreeState& state,
                                                                FilterOptions options);

/// Stereobreite als Fächer, dazu die gemessene Korrelation.
[[nodiscard]] std::unique_ptr<juce::Component> makeStereoScene (juce::AudioProcessorValueTreeState& state,
                                                                const juce::String& widthId,
                                                                std::function<float()> readCorrelation);

/// Bitcrusher: eine Sinuswelle, wie sie nach Bit-Tiefe und Abtastrate aussieht.
[[nodiscard]] std::unique_ptr<juce::Component>
makeCrushScene (juce::AudioProcessorValueTreeState& state, const juce::String& bitsId, const juce::String& rateId);

/// Rotierender Lautsprecher von oben: Horn und Trommel drehen mit der gemessenen Geschwindigkeit.
[[nodiscard]] std::unique_ptr<juce::Component> makeRotorScene (std::function<float()> readHornRateHz);

/// Transienten: ein Schlag vorher (blass) und nachher, Anschlag links, Ausklang rechts.
[[nodiscard]] std::unique_ptr<juce::Component> makeTransientScene (juce::AudioProcessorValueTreeState& state,
                                                                   const juce::String& attackId,
                                                                   const juce::String& sustainId);

/// Tonhöhe: Original und verschobener Ton auf einer Halbton-Skala.
[[nodiscard]] std::unique_ptr<juce::Component> makePitchScene (juce::AudioProcessorValueTreeState& state,
                                                               const juce::String& semitonesId,
                                                               const juce::String& centsId);

/// Testsignal: Wellenform des gewählten Signals in seiner Lautstärke.
[[nodiscard]] std::unique_ptr<juce::Component> makeSignalScene (juce::AudioProcessorValueTreeState& state,
                                                                const juce::String& typeId,
                                                                const juce::String& frequencyId,
                                                                const juce::String& levelId,
                                                                const juce::String& onId);

} // namespace fk::plugins::ui
