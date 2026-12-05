#include "fk/plugins/ui/Scenes.h"

#include "fk/plugins/ui/PluginTheme.h"

#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace fk::plugins::ui
{

namespace
{
using Parameter = juce::RangedAudioParameter;
constexpr float pi = std::numbers::pi_v<float>;

/// Wert in der Einheit des Parameters; fallback, wenn es ihn nicht gibt.
float valueOf (Parameter* parameter, float fallback = 0.0f)
{
    return parameter != nullptr ? parameter->convertFrom0to1 (parameter->getValue()) : fallback;
}

Parameter* find (juce::AudioProcessorValueTreeState& state, const juce::String& id)
{
    return id.isEmpty() ? nullptr : state.getParameter (id);
}

void drawGrid (juce::Graphics& g, juce::Rectangle<float> plot, int columns, int rows)
{
    g.setColour (theme::gridBeat);

    for (int i = 1; i < columns; ++i)
        g.fillRect (plot.getX() + plot.getWidth() * static_cast<float> (i) / static_cast<float> (columns),
                    plot.getY(),
                    1.0f,
                    plot.getHeight());

    for (int i = 1; i < rows; ++i)
        g.fillRect (plot.getX(),
                    plot.getY() + plot.getHeight() * static_cast<float> (i) / static_cast<float> (rows),
                    plot.getWidth(),
                    1.0f);
}

void label (juce::Graphics& g,
            const juce::String& text,
            juce::Rectangle<float> area,
            juce::Justification justification,
            juce::Colour colour = theme::textSecondary)
{
    g.setColour (colour);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (text, area, justification);
}
} // namespace

// ----- LevelProbe -------------------------------------------------------------------------------

void LevelProbe::push (const juce::AudioBuffer<float>& buffer) noexcept
{
    float level = 0.0f;

    for (int channel = 0; channel < juce::jmin (2, buffer.getNumChannels()); ++channel)
        level = juce::jmax (level, buffer.getMagnitude (channel, 0, buffer.getNumSamples()));

    if (level > peak.load (std::memory_order_relaxed))
        peak.store (level, std::memory_order_relaxed);
}

float LevelProbe::readDb() noexcept
{
    return juce::Decibels::gainToDecibels (peak.exchange (0.0f, std::memory_order_relaxed), -100.0f);
}

// ----- ParamScene -------------------------------------------------------------------------------

ParamScene::ParamScene (Config sceneConfig)
    : config (std::move (sceneConfig))
    , startedAt (juce::Time::getMillisecondCounterHiRes())
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    startTimerHz (30);
}

ParamScene::~ParamScene()
{
    stopTimer();
}

juce::Rectangle<float> ParamScene::plotArea() const
{
    return getLocalBounds().toFloat().reduced (8.0f, 6.0f);
}

juce::Point<float> ParamScene::proportionAt (juce::Point<float> position) const
{
    const auto plot = plotArea();
    return { juce::jlimit (0.0f, 1.0f, (position.x - plot.getX()) / juce::jmax (1.0f, plot.getWidth())),
             juce::jlimit (0.0f, 1.0f, (position.y - plot.getY()) / juce::jmax (1.0f, plot.getHeight())) };
}

void ParamScene::timerCallback()
{
    if (config.tick)
        config.tick();

    repaint();
}

void ParamScene::paint (juce::Graphics& g)
{
    g.setColour (theme::backgroundInput);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    const auto plot = plotArea();

    if (config.paint)
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (getLocalBounds());
        config.paint (g, plot, (juce::Time::getMillisecondCounterHiRes() - startedAt) / 1000.0);
    }

    // Hinweis unten rechts auf eigenem Grund, damit er über Kurven lesbar bleibt.
    if (config.hint.isNotEmpty())
    {
        const juce::Font font (juce::FontOptions (11.0f));
        const float width = juce::GlyphArrangement::getStringWidth (font, config.hint) + 10.0f;
        const auto box = juce::Rectangle<float> (plot.getRight() - width, plot.getBottom() - 15.0f, width, 15.0f);
        g.setColour (theme::backgroundInput.withAlpha (0.85f));
        g.fillRoundedRectangle (box, 3.0f);
        label (g, config.hint, box, juce::Justification::centred, theme::textSecondary);
    }
}

void ParamScene::mouseDown (const juce::MouseEvent& event)
{
    dragged = config.axes ? config.axes (proportionAt (event.position)) : Axes {};

    if (dragged.x != nullptr)
    {
        startX = dragged.x->getValue();
        dragged.x->beginChangeGesture();
    }

    if (dragged.y != nullptr)
    {
        startY = dragged.y->getValue();
        dragged.y->beginChangeGesture();
    }
}

void ParamScene::mouseDrag (const juce::MouseEvent& event)
{
    // Relativ zum Griff: Die Grafik springt nicht, und der ganze Regelweg passt in ihre Breite bzw. Höhe.
    const auto plot = plotArea();
    const float fine = event.mods.isShiftDown() ? 0.25f : 1.0f;

    if (dragged.x != nullptr)
        dragged.x->setValueNotifyingHost (
            juce::jlimit (0.0f,
                          1.0f,
                          startX + fine * static_cast<float> (event.getDistanceFromDragStartX()) /
                                       juce::jmax (1.0f, plot.getWidth())));

    if (dragged.y != nullptr)
        dragged.y->setValueNotifyingHost (
            juce::jlimit (0.0f,
                          1.0f,
                          startY - fine * static_cast<float> (event.getDistanceFromDragStartY()) /
                                       juce::jmax (1.0f, plot.getHeight())));
}

void ParamScene::mouseUp (const juce::MouseEvent&)
{
    if (dragged.x != nullptr)
        dragged.x->endChangeGesture();

    if (dragged.y != nullptr)
        dragged.y->endChangeGesture();

    dragged = {};
}

void ParamScene::mouseDoubleClick (const juce::MouseEvent& event)
{
    // Doppelklick setzt die beiden Parameter an dieser Stelle zurück.
    const auto axes = config.axes ? config.axes (proportionAt (event.position)) : Axes {};

    for (auto* parameter : { axes.x, axes.y })
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->getDefaultValue());
}

// ----- Pegelverlauf -----------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeLevelHistoryScene (juce::AudioProcessorValueTreeState& state,
                                                        LevelHistoryOptions options)
{
    struct History
    {
        std::array<float, 300> level {};  ///< dB, Ringpuffer (10 s bei 30 Bildern)
        std::array<float, 300> change {}; ///< dB
        std::size_t next = 0;
    };
    auto history = std::make_shared<History>();
    history->level.fill (-100.0f);
    auto* line = find (state, options.lineId);
    auto* amount = find (state, options.amountId);
    const float minDb = options.minDb;

    ParamScene::Config config;
    config.tick = [history, options]
    {
        history->level[history->next] = options.readLevelDb ? options.readLevelDb() : -100.0f;
        history->change[history->next] = options.readChangeDb ? options.readChangeDb() : 0.0f;
        history->next = (history->next + 1) % history->level.size();
    };
    config.axes = [line, amount] (juce::Point<float>)
    { return ParamScene::Axes { nullptr, line != nullptr ? line : amount }; };
    config.hint = line != nullptr     ? TRANS ("Drag up or down: ") + options.lineLabel
                  : amount != nullptr ? TRANS ("Drag up or down: amount")
                                      : juce::String();
    config.paint = [history, line, minDb, options] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        drawGrid (g, plot, 10, 6);
        const auto yFor = [plot, minDb] (float db)
        { return plot.getBottom() - juce::jlimit (0.0f, 1.0f, (db - minDb) / -minDb) * plot.getHeight(); };
        const auto count = history->level.size();
        const float step = plot.getWidth() / static_cast<float> (count - 1);

        // Eingangspegel als Fläche, das Neueste rechts.
        juce::Path level;
        level.startNewSubPath (plot.getX(), plot.getBottom());

        for (std::size_t i = 0; i < count; ++i)
            level.lineTo (plot.getX() + step * static_cast<float> (i),
                          yFor (history->level[(history->next + i) % count]));

        level.lineTo (plot.getRight(), plot.getBottom());
        level.closeSubPath();
        g.setColour (theme::accent.withAlpha (0.45f));
        g.fillPath (level);

        // Regelung: von oben herab (Absenkung) in Orange, Anhebung in Grün von unten her gedacht nach oben.
        juce::Path change;
        change.startNewSubPath (plot.getX(), plot.getY());

        for (std::size_t i = 0; i < count; ++i)
        {
            const float db = history->change[(history->next + i) % count];
            change.lineTo (plot.getX() + step * static_cast<float> (i),
                           plot.getY() + juce::jlimit (0.0f, 1.0f, std::abs (db) / 24.0f) * plot.getHeight() * 0.6f);
        }

        change.lineTo (plot.getRight(), plot.getY());
        change.closeSubPath();
        const float latest = history->change[(history->next + count - 1) % count];
        g.setColour ((latest > 0.0f ? theme::meterLow : theme::meterHigh).withAlpha (0.75f));
        g.fillPath (change);
        label (g,
               (latest > 0.0f ? "+" : "") + juce::String (latest, 1) + " dB",
               plot.withHeight (14.0f).reduced (4.0f, 0.0f),
               juce::Justification::centredRight,
               theme::textPrimary);

        // Schwelle oder Ceiling als Linie.
        if (line != nullptr)
        {
            const float y = yFor (valueOf (line));
            g.setColour (theme::solo);
            g.fillRect (plot.getX(), y - 1.0f, plot.getWidth(), 2.0f);
            label (g,
                   options.lineLabel + "  " + juce::String (valueOf (line), 1) + " dB",
                   juce::Rectangle<float> (
                       plot.getX() + 44.0f, y < plot.getY() + 18.0f ? y + 3.0f : y - 15.0f, 220.0f, 13.0f),
                   juce::Justification::centredLeft,
                   theme::solo);
        }

        label (g, "0 dB", plot.withHeight (12.0f), juce::Justification::topLeft);
        label (g,
               juce::String (juce::roundToInt (minDb)) + " dB",
               plot.withTop (plot.getBottom() - 12.0f),
               juce::Justification::bottomLeft);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Echos ------------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeEchoScene (juce::AudioProcessorValueTreeState& state, EchoOptions options)
{
    auto* time = find (state, options.timeId);
    auto* sync = find (state, options.syncId);
    auto* note = find (state, options.noteId);
    auto* feedback = find (state, options.feedbackId);
    auto* pingPong = find (state, options.pingPongId);
    auto* rightRatio = find (state, options.rightRatioId);
    auto* mix = find (state, options.mixId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float>)
    { return ParamScene::Axes { valueOf (sync) > 0.5f ? note : time, feedback }; };
    config.hint = TRANS ("Drag sideways: time, up or down: feedback");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        const float delay = juce::jmax (0.001f, options.readDelaySeconds ? options.readDelaySeconds() : 0.3f);
        const float right = delay * valueOf (rightRatio, 100.0f) / 100.0f;
        const float gain = juce::jlimit (0.0f, 1.2f, valueOf (feedback, 30.0f) / 100.0f);
        const float wet = juce::jlimit (0.0f, 1.0f, valueOf (mix, 100.0f) / 100.0f);
        const bool bouncing = valueOf (pingPong) > 0.5f;
        const float span = juce::jlimit (0.4f, 8.0f, delay * 7.5f);
        const float centre = plot.getCentreY();
        const float half = plot.getHeight() / 2.0f - 14.0f;
        const auto xFor = [plot, span] (float seconds)
        { return plot.getX() + 10.0f + (plot.getWidth() - 20.0f) * seconds / span; };

        g.setColour (theme::gridBar);
        g.fillRect (plot.getX(), centre - 0.5f, plot.getWidth(), 1.0f);
        label (g, "L", plot.withHeight (13.0f), juce::Justification::topLeft);
        label (g, "R", plot.withTop (plot.getBottom() - 26.0f).withHeight (13.0f), juce::Justification::bottomLeft);

        // Das Original bei 0.
        g.setColour (theme::textPrimary);
        g.fillRoundedRectangle (xFor (0.0f) - 2.5f, centre - half, 5.0f, half * 2.0f, 2.0f);

        // Die Wiederholungen: jede um das Feedback leiser; bei Ping-Pong wechseln sie die Seite.
        float level = wet;

        for (int tap = 1; tap <= 40 && level > 0.02f; ++tap)
        {
            const float left = delay * static_cast<float> (tap);
            const float rightTime = right * static_cast<float> (tap);
            const auto colour = theme::accent.withAlpha (0.35f + 0.65f * juce::jmin (1.0f, level));
            g.setColour (colour);
            const bool leftSide = ! bouncing || tap % 2 == 1;
            const bool rightSide = ! bouncing || tap % 2 == 0;

            const float height =
                half * std::sqrt (juce::jmin (1.0f, level)); // Wurzel: auch leise Echos bleiben sichtbar

            if (leftSide && left <= span)
                g.fillRoundedRectangle (xFor (left) - 3.0f, centre - height, 6.0f, height, 2.0f);

            if (rightSide && rightTime <= span)
                g.fillRoundedRectangle (xFor (rightTime) - 3.0f, centre, 6.0f, height, 2.0f);

            level *= gain;
        }

        label (g,
               juce::String (juce::roundToInt (delay * 1000.0f)) + " ms",
               juce::Rectangle<float> (xFor (delay) - 40.0f, plot.getY(), 80.0f, 13.0f),
               juce::Justification::centred,
               theme::textPrimary);
        label (g,
               juce::String (span, 1) + " s",
               plot.withTop (plot.getBottom() - 26.0f).withHeight (13.0f),
               juce::Justification::bottomRight);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Nachhall ---------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeDecayScene (juce::AudioProcessorValueTreeState& state, DecayOptions options)
{
    auto* preDelay = find (state, options.preDelayId);
    auto* decay = find (state, options.decayId);
    auto* damping = find (state, options.dampingId);
    auto* early = find (state, options.earlyId);
    auto* mix = find (state, options.mixId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float> proportion)
    {
        return proportion.x < 0.15f || decay == nullptr ? ParamScene::Axes { preDelay, mix }
                                                        : ParamScene::Axes { decay, mix };
    };
    config.hint = decay != nullptr ? TRANS ("Drag sideways: decay (far left: pre-delay), up or down: mix")
                                   : TRANS ("Drag sideways: pre-delay, up or down: mix");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        const float gap = valueOf (preDelay) / 1000.0f;
        const float seconds = decay != nullptr ? valueOf (decay, 2.0f) : 2.0f;
        const float wet = juce::jlimit (0.05f, 1.0f, valueOf (mix, 100.0f) / 100.0f);
        const float span = juce::jmax (1.0f, (gap + seconds) * 1.15f);
        const auto xFor = [plot, span] (float t) { return plot.getX() + plot.getWidth() * t / span; };
        const auto yFor = [plot] (float db)
        { return plot.getY() + juce::jlimit (0.0f, 1.0f, -db / 60.0f) * plot.getHeight(); };
        drawGrid (g, plot, 8, 6);

        // Ausklingen: gerade Linie in dB bis -60 dB nach der Nachhallzeit, als Fläche.
        const float top = juce::Decibels::gainToDecibels (wet);
        juce::Path tail;
        tail.startNewSubPath (xFor (gap), plot.getBottom());
        tail.lineTo (xFor (gap), yFor (top - 4.0f));
        tail.lineTo (xFor (gap + seconds), yFor (-60.0f));
        tail.closeSubPath();
        g.setColour (theme::accent.withAlpha (0.40f));
        g.fillPath (tail);
        g.setColour (theme::accent);
        g.drawLine (xFor (gap), yFor (top - 4.0f), xFor (gap + seconds), yFor (-60.0f), 1.5f);

        // Höhen: klingen mit der Dämpfung schneller ab.
        if (damping != nullptr)
        {
            const float factor = juce::jlimit (
                0.25f, 1.0f, 0.25f + 0.75f * std::log (valueOf (damping, 8000.0f) / 1000.0f) / std::log (20.0f));
            g.setColour (theme::meterMid.withAlpha (0.9f));
            g.drawLine (xFor (gap), yFor (top - 4.0f), xFor (gap + seconds * factor), yFor (-60.0f), 1.2f);
            label (g,
                   TRANS ("Highs"),
                   juce::Rectangle<float> (
                       xFor (gap + seconds * factor * 0.5f) - 70.0f, yFor ((top - 64.0f) / 2.0f) - 2.0f, 66.0f, 13.0f),
                   juce::Justification::centredRight,
                   theme::meterMid);
        }

        // Erste Reflexionen kurz nach der Vorverzögerung.
        if (early != nullptr)
        {
            const float amount = valueOf (early, 50.0f) / 100.0f;
            g.setColour (theme::meterLow.withAlpha (0.9f));
            int index = 0;

            for (const float offset : { 0.008f, 0.019f, 0.027f, 0.041f, 0.056f, 0.073f })
            {
                const float db = top - 3.0f - 2.5f * static_cast<float> (index++) - (1.0f - amount) * 24.0f;
                g.fillRect (xFor (gap + offset) - 1.0f, yFor (db), 2.0f, plot.getBottom() - yFor (db));
            }
        }

        // Das Original.
        g.setColour (theme::textPrimary);
        g.fillRoundedRectangle (xFor (0.0f), plot.getY(), 4.0f, plot.getHeight(), 2.0f);

        if (decay != nullptr)
            label (g,
                   juce::String (seconds, 2) + " s",
                   juce::Rectangle<float> (xFor (gap + seconds) - 70.0f, plot.getBottom() - 46.0f, 66.0f, 13.0f),
                   juce::Justification::centredRight,
                   theme::textPrimary);

        if (gap > 0.001f)
            label (g,
                   juce::String (juce::roundToInt (gap * 1000.0f)) + " ms",
                   juce::Rectangle<float> (xFor (0.0f) + 8.0f, plot.getY(), 80.0f, 13.0f),
                   juce::Justification::centredLeft);

        label (
            g, "-60 dB", plot.withTop (plot.getBottom() - 26.0f).withHeight (13.0f), juce::Justification::bottomLeft);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Modulation -------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeLfoScene (juce::AudioProcessorValueTreeState& state, LfoOptions options)
{
    auto* rate = find (state, options.rateId);
    auto* depth = find (state, options.depthId);
    auto* shape = find (state, options.shapeId);
    auto* width = find (state, options.widthId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float>) { return ParamScene::Axes { rate, depth }; };
    config.hint = rate != nullptr ? TRANS ("Drag sideways: rate, up or down: depth") : TRANS ("Drag up or down: depth");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double seconds)
    {
        const float hz = juce::jmax (0.01f, options.readRateHz ? options.readRateHz() : valueOf (rate, 1.0f));
        const float amount = juce::jlimit (0.0f, 1.0f, valueOf (depth, 50.0f) / 100.0f);
        const int kind = juce::roundToInt (valueOf (shape));
        const float offset = juce::jlimit (0.0f, 1.0f, valueOf (width) / 100.0f) * 0.5f; // bis zu einer halben Periode
        constexpr float window = 2.0f;                                                   // sichtbare Sekunden
        const float centre = plot.getCentreY();
        const float half = (plot.getHeight() / 2.0f - 12.0f) * amount;
        const auto wave = [kind] (float phase)
        {
            phase -= std::floor (phase);

            if (kind == 1)
                return 1.0f - 4.0f * std::abs (phase - 0.5f);

            if (kind == 2)
                return phase < 0.5f ? 1.0f : -1.0f;

            return std::sin (2.0f * pi * phase);
        };
        drawGrid (g, plot, 8, 4);
        g.setColour (theme::gridBar);
        g.fillRect (plot.getX(), centre - 0.5f, plot.getWidth(), 1.0f);
        const float now = static_cast<float> (std::fmod (seconds, 1000.0));

        const auto draw = [&] (float phaseOffset, juce::Colour colour)
        {
            juce::Path path;

            for (int x = 0; x <= static_cast<int> (plot.getWidth()); x += 2)
            {
                const float t = now - window + window * static_cast<float> (x) / plot.getWidth();
                const float y = centre - half * wave (t * hz + phaseOffset);

                if (x == 0)
                    path.startNewSubPath (plot.getX(), y);
                else
                    path.lineTo (plot.getX() + static_cast<float> (x), y);
            }

            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (1.8f));
            // Der laufende Punkt: wo die Modulation gerade steht.
            g.fillEllipse (plot.getRight() - 5.0f, centre - half * wave (now * hz + phaseOffset) - 5.0f, 10.0f, 10.0f);
        };

        if (offset > 0.001f)
            draw (offset, theme::meterMid);

        draw (0.0f, theme::accent);
        label (g, options.label, plot.withHeight (13.0f), juce::Justification::topLeft);
        label (g,
               juce::String (hz, hz < 1.0f ? 2 : 1) + " Hz",
               plot.withHeight (13.0f),
               juce::Justification::topRight,
               theme::textPrimary);

        if (offset > 0.001f)
            label (g,
                   "L / R",
                   plot.withTop (plot.getBottom() - 26.0f).withHeight (13.0f),
                   juce::Justification::bottomLeft);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Filter -----------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeFilterScene (juce::AudioProcessorValueTreeState& state, FilterOptions options)
{
    auto* type = find (state, options.typeId);
    auto* cutoff = find (state, options.cutoffId);
    auto* resonance = find (state, options.resonanceId);
    auto* sweep = find (state, options.sweepId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float>) { return ParamScene::Axes { cutoff, resonance }; };
    config.hint = TRANS ("Drag sideways: frequency, up or down: resonance");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        const float hz = juce::jlimit (20.0f, 20000.0f, valueOf (cutoff, 1000.0f));
        const float q = 0.5f + 11.5f * std::pow (juce::jlimit (0.0f, 1.0f, valueOf (resonance, 40.0f) / 100.0f), 2.0f);
        const int kind = juce::roundToInt (valueOf (type));
        const auto xFor = [plot] (float f)
        { return plot.getX() + plot.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); };
        const auto yFor = [plot] (float db)
        { return plot.getY() + juce::jlimit (0.0f, 1.0f, (24.0f - db) / 72.0f) * plot.getHeight(); };
        // Betrag eines Filters zweiter Ordnung (analog): Tiefpass, Bandpass oder Hochpass.
        const auto magnitudeDb = [kind, q] (float ratio)
        {
            const float denominator =
                std::sqrt ((1.0f - ratio * ratio) * (1.0f - ratio * ratio) + (ratio / q) * (ratio / q));
            const float numerator = kind == 0 ? 1.0f : kind == 1 ? ratio / q : ratio * ratio;
            return juce::Decibels::gainToDecibels (numerator / juce::jmax (1.0e-6f, denominator), -100.0f);
        };

        g.setColour (theme::gridBeat);

        for (const float f : { 100.0f, 1000.0f, 10000.0f })
            g.fillRect (xFor (f), plot.getY(), 1.0f, plot.getHeight());

        g.setColour (theme::gridBar);
        g.fillRect (plot.getX(), yFor (0.0f), plot.getWidth(), 1.0f);

        // Bereich, den die Modulation überstreicht.
        if (const float octaves = std::abs (valueOf (sweep)); octaves > 0.01f)
        {
            const float low = xFor (juce::jmax (20.0f, hz * std::pow (2.0f, -octaves)));
            const float high = xFor (juce::jmin (20000.0f, hz * std::pow (2.0f, octaves)));
            g.setColour (theme::meterMid.withAlpha (0.12f));
            g.fillRect (low, plot.getY(), high - low, plot.getHeight());
        }

        juce::Path curve;

        for (int x = 0; x <= static_cast<int> (plot.getWidth()); x += 2)
        {
            const float f = 20.0f * std::pow (1000.0f, static_cast<float> (x) / plot.getWidth());
            const float y = yFor (magnitudeDb (f / hz));

            if (x == 0)
                curve.startNewSubPath (plot.getX(), y);
            else
                curve.lineTo (plot.getX() + static_cast<float> (x), y);
        }

        auto filled = curve;
        filled.lineTo (plot.getRight(), plot.getBottom());
        filled.lineTo (plot.getX(), plot.getBottom());
        filled.closeSubPath();
        g.setColour (theme::accent.withAlpha (0.25f));
        g.fillPath (filled);
        g.setColour (theme::accent);
        g.strokePath (curve, juce::PathStrokeType (1.8f));
        g.setColour (theme::textPrimary);
        g.fillEllipse (xFor (hz) - 5.0f, yFor (magnitudeDb (1.0f)) - 5.0f, 10.0f, 10.0f);
        label (g,
               hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz",
               plot.withHeight (13.0f),
               juce::Justification::topRight,
               theme::textPrimary);
        label (g, "20 Hz", plot.withTop (plot.getBottom() - 26.0f).withHeight (13.0f), juce::Justification::bottomLeft);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Stereo -----------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeStereoScene (juce::AudioProcessorValueTreeState& state,
                                                  const juce::String& widthId,
                                                  std::function<float()> readCorrelation)
{
    auto* width = find (state, widthId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float>) { return ParamScene::Axes { width, nullptr }; };
    config.hint = TRANS ("Drag sideways: width");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        // Fächer: 100 % = 90 Grad (normales Stereo), 0 % = Strich in der Mitte, 200 % = Halbkreis.
        const float amount = juce::jlimit (0.0f, 2.0f, valueOf (width, 100.0f) / 100.0f);
        const auto base = juce::Point<float> (plot.getCentreX(), plot.getBottom() - 22.0f);
        const float radius = juce::jmin (plot.getHeight() - 30.0f, plot.getWidth() / 2.0f - 20.0f);
        const float halfAngle = juce::jmax (0.02f, amount * pi / 4.0f);

        g.setColour (theme::gridBar);
        juce::Path outline;
        outline.addCentredArc (base.x, base.y, radius, radius, 0.0f, -pi / 2.0f, pi / 2.0f, true);
        g.strokePath (outline, juce::PathStrokeType (1.0f));
        juce::Path normal;
        normal.addCentredArc (base.x, base.y, radius * 0.5f, radius * 0.5f, 0.0f, -pi / 4.0f, pi / 4.0f, true);
        g.strokePath (normal, juce::PathStrokeType (1.0f));

        juce::Path fan;
        fan.startNewSubPath (base);
        fan.addCentredArc (base.x, base.y, radius, radius, 0.0f, -halfAngle, halfAngle);
        fan.closeSubPath();
        g.setColour (theme::accent.withAlpha (0.35f));
        g.fillPath (fan);
        g.setColour (theme::accent);
        g.strokePath (fan, juce::PathStrokeType (1.5f));
        label (g,
               "L",
               juce::Rectangle<float> (base.x - radius - 18.0f, base.y - 7.0f, 14.0f, 14.0f),
               juce::Justification::centred);
        label (g,
               "R",
               juce::Rectangle<float> (base.x + radius + 4.0f, base.y - 7.0f, 14.0f, 14.0f),
               juce::Justification::centred);
        label (g,
               juce::String (juce::roundToInt (amount * 100.0f)) + " %",
               plot.withHeight (13.0f),
               juce::Justification::topRight,
               theme::textPrimary);

        // Korrelation: Balken von -1 bis +1.
        const float correlation = juce::jlimit (-1.0f, 1.0f, readCorrelation ? readCorrelation() : 1.0f);
        const auto meter =
            juce::Rectangle<float> (plot.getX() + 40.0f, plot.getBottom() - 12.0f, plot.getWidth() - 80.0f, 6.0f);
        g.setColour (theme::gridBar);
        g.fillRoundedRectangle (meter, 3.0f);
        const float middle = meter.getCentreX();
        const float end = middle + correlation * meter.getWidth() / 2.0f;
        g.setColour (correlation < 0.0f ? theme::meterClip : theme::meterLow);
        g.fillRoundedRectangle (
            juce::jmin (middle, end), meter.getY(), std::abs (end - middle), meter.getHeight(), 3.0f);
        label (g,
               "-1",
               meter.withX (meter.getX() - 26.0f).withWidth (22.0f).expanded (0.0f, 4.0f),
               juce::Justification::centredRight);
        label (g,
               "+1",
               meter.withX (meter.getRight() + 4.0f).withWidth (22.0f).expanded (0.0f, 4.0f),
               juce::Justification::centredLeft);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Bitcrusher -------------------------------------------------------------------------------

std::unique_ptr<juce::Component>
makeCrushScene (juce::AudioProcessorValueTreeState& state, const juce::String& bitsId, const juce::String& rateId)
{
    auto* bits = find (state, bitsId);
    auto* rate = find (state, rateId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float>) { return ParamScene::Axes { rate, bits }; };
    config.hint = TRANS ("Drag sideways: sample rate, up or down: bits");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        // Zwei Perioden eines 500-Hz-Tons (4 ms): gehalten im Takt der Abtastrate, gerundet auf die Stufen der
        // Bit-Tiefe.
        const float levels = std::pow (2.0f, juce::jlimit (1.0f, 24.0f, valueOf (bits, 8.0f)) - 1.0f);
        const float samples = juce::jmax (2.0f, valueOf (rate, 48000.0f) * 0.004f);
        const float centre = plot.getCentreY();
        const float half = plot.getHeight() / 2.0f - 10.0f;
        drawGrid (g, plot, 8, 4);

        juce::Path original;
        juce::Path crushed;

        for (int x = 0; x <= static_cast<int> (plot.getWidth()); ++x)
        {
            const float position = static_cast<float> (x) / plot.getWidth();
            const float held = std::floor (position * samples) / samples;
            const float value = std::round (std::sin (4.0f * pi * held) * levels) / levels;
            const float px = plot.getX() + static_cast<float> (x);

            if (x == 0)
            {
                original.startNewSubPath (px, centre);
                crushed.startNewSubPath (px, centre - half * value);
            }
            else
            {
                original.lineTo (px, centre - half * std::sin (4.0f * pi * position));
                crushed.lineTo (px, centre - half * value);
            }
        }

        g.setColour (theme::textDisabled);
        g.strokePath (original, juce::PathStrokeType (1.0f));
        g.setColour (theme::accent);
        g.strokePath (crushed, juce::PathStrokeType (1.8f));
        label (g,
               juce::String (valueOf (bits, 8.0f), 1) + " bit   " +
                   juce::String (juce::roundToInt (valueOf (rate, 48000.0f))) + " Hz",
               plot.withHeight (13.0f),
               juce::Justification::topRight,
               theme::textPrimary);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Rotor ------------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeRotorScene (std::function<float()> readHornRateHz)
{
    struct Angles
    {
        double horn = 0.0;
        double drum = 0.0;
        double last = 0.0;
        float rate = 0.0f;
    };
    auto angles = std::make_shared<Angles>();

    ParamScene::Config config;
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double seconds)
    {
        // Winkel aus der gemessenen Drehzahl weiterzählen; die schwere Trommel dreht etwas langsamer.
        const double elapsed = juce::jlimit (0.0, 0.2, seconds - angles->last);
        angles->last = seconds;
        angles->rate = readHornRateHz ? readHornRateHz() : 0.0f;
        angles->horn += 2.0 * std::numbers::pi * static_cast<double> (angles->rate) * elapsed;
        angles->drum -= 2.0 * std::numbers::pi * static_cast<double> (angles->rate) * 0.85 * elapsed;

        const float radius = juce::jmin (plot.getHeight() / 2.0f - 12.0f, plot.getWidth() / 4.0f - 20.0f);
        const auto drawRotor =
            [&g, radius] (
                juce::Point<float> centre, double angle, juce::Colour colour, float opening, const juce::String& name)
        {
            g.setColour (theme::gridBar);
            g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.5f);
            juce::Path wedge;
            wedge.startNewSubPath (centre);
            wedge.addCentredArc (centre.x, centre.y, radius, radius, static_cast<float> (angle), -opening, opening);
            wedge.closeSubPath();
            g.setColour (colour.withAlpha (0.45f));
            g.fillPath (wedge);
            g.setColour (colour);
            g.strokePath (wedge, juce::PathStrokeType (1.5f));
            g.fillEllipse (centre.x - 4.0f, centre.y - 4.0f, 8.0f, 8.0f);
            label (g,
                   name,
                   juce::Rectangle<float> (centre.x - 60.0f, centre.y + radius + 1.0f, 120.0f, 12.0f),
                   juce::Justification::centred);
        };
        drawRotor ({ plot.getX() + plot.getWidth() * 0.3f, plot.getCentreY() - 4.0f },
                   angles->horn,
                   theme::accent,
                   0.35f,
                   TRANS ("Horn"));
        drawRotor ({ plot.getX() + plot.getWidth() * 0.7f, plot.getCentreY() - 4.0f },
                   angles->drum,
                   theme::meterMid,
                   0.9f,
                   TRANS ("Drum"));
        label (g,
               juce::String (angles->rate, 1) + " Hz",
               plot.withHeight (13.0f),
               juce::Justification::topRight,
               theme::textPrimary);
    };
    auto scene = std::make_unique<ParamScene> (std::move (config));
    scene->setMouseCursor (juce::MouseCursor::NormalCursor);
    return scene;
}

// ----- Transienten ------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeTransientScene (juce::AudioProcessorValueTreeState& state,
                                                     const juce::String& attackId,
                                                     const juce::String& sustainId)
{
    auto* attack = find (state, attackId);
    auto* sustain = find (state, sustainId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float> proportion)
    { return ParamScene::Axes { nullptr, proportion.x < 0.3f ? attack : sustain }; };
    config.hint = TRANS ("Drag up or down: left attack, right sustain");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        // Hüllkurve eines Schlags: kurze Spitze, dann Ausklang. Anschlag hebt oder senkt die Spitze,
        // Sustain den Ausklang.
        const float attackGain = std::pow (2.0f, valueOf (attack) / 100.0f);   // ±6 dB an der Spitze
        const float sustainGain = std::pow (2.0f, valueOf (sustain) / 100.0f); // ±6 dB im Ausklang
        const auto envelope = [] (float t, float peakGain, float tailGain)
        {
            const float rise = juce::jmin (1.0f, t / 0.02f);
            const float peak = std::exp (-t / 0.035f);
            const float tail = 0.45f * std::exp (-t / 0.35f);
            return rise * (peak * peakGain * 0.55f + tail * tailGain);
        };
        drawGrid (g, plot, 10, 4);
        g.setColour (theme::gridBar);
        g.fillRect (plot.getX() + plot.getWidth() * 0.3f, plot.getY(), 1.0f, plot.getHeight());

        const auto path = [&] (float peakGain, float tailGain)
        {
            juce::Path p;
            p.startNewSubPath (plot.getX(), plot.getBottom());

            for (int x = 0; x <= static_cast<int> (plot.getWidth()); x += 2)
                p.lineTo (
                    plot.getX() + static_cast<float> (x),
                    plot.getBottom() -
                        juce::jmin (1.0f, envelope (static_cast<float> (x) / plot.getWidth(), peakGain, tailGain)) *
                            (plot.getHeight() - 6.0f));

            return p;
        };
        g.setColour (theme::textDisabled);
        g.strokePath (path (1.0f, 1.0f), juce::PathStrokeType (1.0f));
        auto shaped = path (attackGain, sustainGain);
        auto filled = shaped;
        filled.lineTo (plot.getRight(), plot.getBottom());
        filled.closeSubPath();
        g.setColour (theme::accent.withAlpha (0.3f));
        g.fillPath (filled);
        g.setColour (theme::accent);
        g.strokePath (shaped, juce::PathStrokeType (1.8f));
        label (g,
               TRANS ("Attack") + "  " + juce::String (juce::roundToInt (valueOf (attack))) + " %",
               plot.withHeight (13.0f).withWidth (plot.getWidth() * 0.3f),
               juce::Justification::centred,
               theme::textPrimary);
        label (g,
               TRANS ("Sustain") + "  " + juce::String (juce::roundToInt (valueOf (sustain))) + " %",
               plot.withHeight (13.0f).withTrimmedLeft (plot.getWidth() * 0.3f),
               juce::Justification::centred,
               theme::textPrimary);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Tonhöhe ----------------------------------------------------------------------------------

std::unique_ptr<juce::Component>
makePitchScene (juce::AudioProcessorValueTreeState& state, const juce::String& semitonesId, const juce::String& centsId)
{
    auto* semitones = find (state, semitonesId);
    auto* cents = find (state, centsId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float>) { return ParamScene::Axes { semitones, cents }; };
    config.hint = TRANS ("Drag sideways: semitones, up or down: cents");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double)
    {
        // Skala von -24 bis +24 Halbtönen: das Original in der Mitte, der verschobene Ton als Marke.
        const float shift = valueOf (semitones) + valueOf (cents) / 100.0f;
        const auto xFor = [plot] (float value)
        { return plot.getX() + 12.0f + (plot.getWidth() - 24.0f) * (value + 24.0f) / 48.0f; };
        const float base = plot.getBottom() - 24.0f;

        for (int step = -24; step <= 24; ++step)
        {
            const bool octave = step % 12 == 0;
            g.setColour (octave ? theme::gridBar.brighter (0.3f) : theme::gridBar);
            g.fillRect (xFor (static_cast<float> (step)) - 0.5f,
                        base - (octave                              ? 26.0f
                                : step % 12 == 7 || step % 12 == -5 ? 16.0f
                                                                    : 9.0f),
                        1.0f,
                        octave ? 26.0f : 16.0f);

            if (octave)
                label (g,
                       step == 0 ? juce::String ("0") : (step > 0 ? "+" : "") + juce::String (step),
                       juce::Rectangle<float> (xFor (static_cast<float> (step)) - 20.0f, base + 2.0f, 40.0f, 12.0f),
                       juce::Justification::centred);
        }

        g.setColour (theme::textSecondary);
        g.fillEllipse (xFor (0.0f) - 5.0f, base - 44.0f, 10.0f, 10.0f);
        g.setColour (theme::accent);
        g.drawLine (xFor (0.0f), base - 39.0f, xFor (shift), base - 39.0f, 2.0f);
        g.fillEllipse (xFor (shift) - 7.0f, base - 46.0f, 14.0f, 14.0f);
        const float ratio = std::pow (2.0f, shift / 12.0f);
        label (g,
               (shift > 0.0f ? "+" : "") + juce::String (shift, 2) + " st   x " + juce::String (ratio, 3),
               plot.withHeight (13.0f),
               juce::Justification::topRight,
               theme::textPrimary);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

// ----- Testsignal -------------------------------------------------------------------------------

std::unique_ptr<juce::Component> makeSignalScene (juce::AudioProcessorValueTreeState& state,
                                                  const juce::String& typeId,
                                                  const juce::String& frequencyId,
                                                  const juce::String& levelId,
                                                  const juce::String& onId)
{
    auto* type = find (state, typeId);
    auto* frequency = find (state, frequencyId);
    auto* level = find (state, levelId);
    auto* on = find (state, onId);

    ParamScene::Config config;
    config.axes = [=] (juce::Point<float>) { return ParamScene::Axes { frequency, level }; };
    config.hint = TRANS ("Drag sideways: frequency, up or down: level");
    config.paint = [=] (juce::Graphics& g, juce::Rectangle<float> plot, double seconds)
    {
        const int kind = juce::roundToInt (valueOf (type));
        const float gain = juce::Decibels::decibelsToGain (valueOf (level, -18.0f));
        const bool running = valueOf (on) > 0.5f;
        const float centre = plot.getCentreY();
        const float half = (plot.getHeight() / 2.0f - 8.0f) * juce::jmin (1.0f, std::sqrt (gain) * 1.2f);
        const float hz = valueOf (frequency, 1000.0f);
        drawGrid (g, plot, 8, 4);
        juce::Path path;
        juce::Random random (running ? static_cast<int> (seconds * 30.0) : 7);

        for (int x = 0; x <= static_cast<int> (plot.getWidth()); x += kind == 0 || kind == 3 ? 1 : 2)
        {
            const float position = static_cast<float> (x) / plot.getWidth();
            float value = 0.0f;

            if (kind == 0) // Sinus: 10 ms Fenster
                value = std::sin (2.0f * pi * hz * 0.01f * position);
            else if (kind == 3) // Sweep: Frequenz steigt über die Breite
                value = std::sin (2.0f * pi * 3.0f * (std::pow (40.0f, position) - 1.0f));
            else // Rauschen: weiß zackig, rosa etwas ruhiger
                value = kind == 2 ? 0.6f * (random.nextFloat() + random.nextFloat() - 1.0f)
                                  : random.nextFloat() * 2.0f - 1.0f;

            if (x == 0)
                path.startNewSubPath (plot.getX(), centre - half * value);
            else
                path.lineTo (plot.getX() + static_cast<float> (x), centre - half * value);
        }

        g.setColour (running ? theme::accent : theme::textDisabled);
        g.strokePath (path, juce::PathStrokeType (1.5f));
        label (g,
               running ? juce::String (valueOf (level, -18.0f), 1) + " dB" : TRANS ("off"),
               plot.withHeight (13.0f),
               juce::Justification::topRight,
               theme::textPrimary);
    };
    return std::make_unique<ParamScene> (std::move (config));
}

} // namespace fk::plugins::ui
