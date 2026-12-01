#include "fk/plugins/ui/StartCard.h"

#include "fk/plugins/ui/PluginTheme.h"

namespace fk::plugins::ui
{

namespace
{

constexpr int cardWidth = 620;
constexpr int cardHeight = 380;
constexpr int logoRowExtra = 52; // Familienfelder mit Logo sind um so viel höher
constexpr int timerHz = 30;
constexpr float loadSeconds = 2.4f;
constexpr float fadeSeconds = 0.35f;

juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace

StartCard::StartCard (StartCardInfo infoToShow)
    : info (std::move (infoToShow))
{
    setInterceptsMouseClicks (true, false);
    setVisible (false);
    launch = [] (const juce::String& url) { juce::URL (url).launchInDefaultBrowser(); };
}

void StartCard::setInfo (StartCardInfo infoToShow)
{
    info = std::move (infoToShow);
    layout();
    repaint();
}

void StartCard::open (bool autoClose)
{
    automatic = autoClose;
    closing = false;
    progress = autoClose ? 0.0f : 1.0f;
    alpha = 1.0f;
    hovered = -1;
    setVisible (true);
    toFront (false);
    layout();
    repaint();

    if (autoClose)
        startTimerHz (timerHz);
    else
        stopTimer();
}

void StartCard::close()
{
    stopTimer();
    setVisible (false);
}

bool StartCard::isOpen() const noexcept
{
    return isVisible();
}

juce::Rectangle<int> StartCard::getCardBounds() const noexcept
{
    return card;
}

void StartCard::resized()
{
    layout();
}

void StartCard::layout()
{
    withLogos = false;

    for (const auto& member : info.family)
        withLogos = withLogos || member.logo.isValid();

    card = getLocalBounds().withSizeKeepingCentre (juce::jmin (cardWidth, getWidth() - 16),
                                                   juce::jmin (cardHeight + (withLogos ? logoRowExtra : 0), getHeight() - 16));
    hits.clear();
    linkBounds.clear();
    memberBounds.clear();

    // Rechte Spalte: Links untereinander.
    auto content = card.reduced (26, 22);
    auto top = content.removeFromTop (150);
    top.removeFromLeft (230); // Logo
    auto right = top.withTrimmedLeft (18).withTrimmedTop (62);

    for (const auto& link : info.links)
    {
        const auto row = right.removeFromTop (21);
        const int width = juce::GlyphArrangement::getStringWidthInt (font (13.0f), link.label) + 18;
        const auto bounds = row.withWidth (juce::jmin (width, row.getWidth()));
        linkBounds.push_back (bounds);
        hits.push_back ({ bounds, link.url });
    }

    // Familie: gleich breite Felder in einer Reihe.
    content.removeFromTop (14 + 18);
    auto row = content.removeFromTop (64 + (withLogos ? logoRowExtra : 0));

    if (! info.family.empty())
    {
        const int gap = 8;
        const int width = (row.getWidth() - gap * (static_cast<int> (info.family.size()) - 1)) / static_cast<int> (info.family.size());

        for (const auto& member : info.family)
        {
            const auto bounds = row.removeFromLeft (width);
            row.removeFromLeft (gap);
            memberBounds.push_back (bounds);

            if (member.url.isNotEmpty())
                hits.push_back ({ bounds, member.url });
        }
    }
}

juce::String StartCard::urlAt (juce::Point<int> position) const
{
    for (const auto& hit : hits)
        if (hit.bounds.contains (position))
            return hit.url;

    return {};
}

void StartCard::paint (juce::Graphics& g)
{
    g.setOpacity (1.0f);
    g.fillAll (juce::Colours::black.withAlpha (0.74f * alpha));
    g.beginTransparencyLayer (alpha);

    // Karte: dunkler Grund, oben ein Schein in der Produktfarbe, feiner Rand.
    const auto area = card.toFloat();
    g.setColour (juce::Colour (0xff101216));
    g.fillRoundedRectangle (area, 10.0f);
    g.setGradientFill (juce::ColourGradient (info.colour.withAlpha (0.20f), area.getRight(), area.getY(), info.colour.withAlpha (0.0f), area.getCentreX(),
                                             area.getCentreY() + 40.0f, true));
    g.fillRoundedRectangle (area, 10.0f);
    g.setColour (info.colour.withAlpha (0.55f));
    g.drawRoundedRectangle (area.reduced (0.5f), 10.0f, 1.0f);

    auto content = card.reduced (26, 22);
    auto top = content.removeFromTop (150);

    // Logo: das echte Bild, unverzerrt.
    if (info.logo.isValid())
        g.drawImage (info.logo, top.removeFromLeft (230).toFloat().reduced (2.0f), juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
    else
        top.removeFromLeft (230);

    auto right = top.withTrimmedLeft (18);
    g.setColour (theme::textPrimary);
    g.setFont (font (24.0f, true));
    g.drawText (info.title, right.removeFromTop (30), juce::Justification::centredLeft, true);
    g.setColour (theme::textSecondary);
    g.setFont (font (12.5f));
    g.drawText (info.tagline, right.removeFromTop (17), juce::Justification::centredLeft, true);
    g.setColour (theme::textDisabled);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain)));
    g.drawText (info.build, right.removeFromTop (15), juce::Justification::centredLeft, true);

    for (std::size_t index = 0; index < info.links.size() && index < linkBounds.size(); ++index)
    {
        const bool over = hovered >= 0 && hits[static_cast<std::size_t> (hovered)].bounds == linkBounds[index];
        g.setColour (over ? juce::Colours::white : info.colour);
        g.setFont (font (13.0f, over));
        g.drawText (juce::String::fromUTF8 ("\xe2\x80\xba ") + info.links[index].label, linkBounds[index], juce::Justification::centredLeft, true);
    }

    // Familie
    content.removeFromTop (14);
    g.setColour (theme::textDisabled);
    g.setFont (font (10.5f, true));
    g.drawText (info.familyTitle.toUpperCase(), content.removeFromTop (18), juce::Justification::centredLeft, false);

    for (std::size_t index = 0; index < info.family.size() && index < memberBounds.size(); ++index)
    {
        const auto& member = info.family[index];
        const auto bounds = memberBounds[index];
        const bool linked = member.url.isNotEmpty();
        const bool over = hovered >= 0 && hits[static_cast<std::size_t> (hovered)].bounds == bounds;
        g.setColour (over ? juce::Colour (0xff23272e) : juce::Colour (0xff181b20));
        g.fillRoundedRectangle (bounds.toFloat(), 5.0f);
        g.setColour (over ? info.colour : theme::borderStrong);
        g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), 5.0f, 1.0f);
        auto text = bounds.reduced (8, 9);

        if (withLogos)
        {
            const auto picture = text.removeFromTop (logoRowExtra - 4).toFloat();
            text.removeFromTop (4);

            if (member.logo.isValid())
            {
                g.setOpacity (linked ? 1.0f : 0.45f);
                g.drawImage (member.logo, picture, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid | juce::RectanglePlacement::onlyReduceInSize);
                g.setOpacity (1.0f);
            }
        }

        g.setColour (linked ? theme::textPrimary : theme::textDisabled);
        g.setFont (font (13.0f, true));
        g.drawText (member.name, text.removeFromTop (20), juce::Justification::centredLeft, true);
        g.setColour (linked ? theme::textSecondary : theme::textDisabled);
        g.setFont (font (10.5f));
        g.drawFittedText (member.note, text, juce::Justification::topLeft, 2);
    }

    // Fuß: Ladebalken, Rechtliches, Hinweis.
    auto foot = card.reduced (26, 16).removeFromBottom (34);
    const auto bar = foot.removeFromTop (3).toFloat();
    g.setColour (juce::Colour (0xff23272e));
    g.fillRoundedRectangle (bar, 1.5f);
    g.setColour (info.colour);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, progress)), 1.5f);
    foot.removeFromTop (8);
    g.setColour (theme::textDisabled);
    g.setFont (font (10.5f));
    g.drawText (info.legal, foot, juce::Justification::centredLeft, true);
    g.drawText (automatic && progress < 1.0f ? info.loadingText : info.continueText, foot, juce::Justification::centredRight, true);

    g.endTransparencyLayer();
}

void StartCard::mouseDown (const juce::MouseEvent& event)
{
    if (const auto url = urlAt (event.getPosition()); url.isNotEmpty())
    {
        if (launch)
            launch (url);

        // Wer einen Link anklickt, liest die Karte: nicht mehr von selbst schließen.
        automatic = false;
        progress = 1.0f;
        alpha = 1.0f;
        closing = false;
        stopTimer();
        repaint();
        return;
    }

    close();
}

void StartCard::mouseMove (const juce::MouseEvent& event)
{
    int now = -1;

    for (std::size_t index = 0; index < hits.size(); ++index)
        if (hits[index].bounds.contains (event.getPosition()))
            now = static_cast<int> (index);

    // Die Maus auf der Karte hält sie offen.
    if (automatic && card.contains (event.getPosition()) && ! closing)
        progress = juce::jmin (progress, 0.999f);

    if (now != hovered)
    {
        hovered = now;
        setMouseCursor (now >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void StartCard::mouseExit (const juce::MouseEvent&)
{
    if (hovered != -1)
    {
        hovered = -1;
        repaint();
    }
}

void StartCard::timerCallback()
{
    if (! closing)
    {
        const bool held = card.contains (getMouseXYRelative());
        progress = juce::jmin (1.0f, progress + 1.0f / (loadSeconds * static_cast<float> (timerHz)));

        if (progress >= 1.0f && ! held)
            closing = true;
    }
    else
    {
        alpha -= 1.0f / (fadeSeconds * static_cast<float> (timerHz));

        if (alpha <= 0.0f)
        {
            close();
            return;
        }
    }

    repaint();
}

} // namespace fk::plugins::ui
