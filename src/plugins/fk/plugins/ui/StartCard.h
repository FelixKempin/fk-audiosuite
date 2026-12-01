#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace fk::plugins::ui
{

/// Was die Startkarte zeigt. Die Karte kennt kein Produkt: Logo, Farbe, Zeilen, Links und die Produktfamilie
/// kommen vom Aufrufer (jedes FK-Plugin und die DAW). Auch die Texte, damit das Fundament keine
/// Übersetzungen dafür braucht.
struct StartCardInfo
{
    struct Link
    {
        juce::String label;
        juce::String url; ///< https://… oder mailto:…
    };

    struct Member
    {
        juce::String name;
        juce::String note; ///< z. B. „Amps and effects“ oder „Coming soon“
        juce::String url;  ///< leer: kein Link (noch nicht erschienen)
        juce::Image logo;  ///< optional: das echte Produktlogo über dem Namen
    };

    juce::Image logo;          ///< das echte Produktlogo, unverändert
    juce::Colour colour;       ///< Produktfarbe aus dem Brand-Kit
    juce::String title;        ///< „FK Wave Pro“
    juce::String tagline;
    juce::String build;        ///< „Version 1.0.0 · VST3 · built Dec 1 2026“
    std::vector<Link> links;
    juce::String familyTitle;
    std::vector<Member> family;
    juce::String legal;
    juce::String loadingText;  ///< „Loading...“
    juce::String continueText; ///< „Click anywhere to continue“
};

/// Startkarte als Overlay über dem ganzen Fenster: abgedunkelter Grund, in der Mitte eine Karte mit Logo,
/// Version, Links und der Produktfamilie. Beim ersten Öffnen läuft ein Ladebalken, danach blendet die Karte
/// von selbst aus; von Hand geöffnet (Klick auf das Logo im Kopf) bleibt sie, bis man daneben klickt.
class StartCard final : public juce::Component, private juce::Timer
{
public:
    explicit StartCard (StartCardInfo info);

    /// Zeigen. autoClose: mit Ladebalken, schließt sich selbst.
    /// Neuer Inhalt (Ausgabe oder Sprache haben sich geändert).
    void setInfo (StartCardInfo info);
    void open (bool autoClose);
    void close();
    [[nodiscard]] bool isOpen() const noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;

    /// Für Tests: die Adresse unter einem Punkt (leer: keine).
    [[nodiscard]] juce::String urlAt (juce::Point<int> position) const;
    [[nodiscard]] juce::Rectangle<int> getCardBounds() const noexcept;

    /// Öffnet Adressen; Tests setzen eine eigene Funktion.
    std::function<void (const juce::String&)> launch;

private:
    struct Hit
    {
        juce::Rectangle<int> bounds;
        juce::String url;
    };

    void timerCallback() override;
    void layout();

    StartCardInfo info;
    juce::Rectangle<int> card;
    std::vector<Hit> hits;
    std::vector<juce::Rectangle<int>> linkBounds;
    std::vector<juce::Rectangle<int>> memberBounds;
    int hovered = -1;
    bool closing = false;
    bool automatic = false;
    bool withLogos = false;
    float progress = 0.0f; ///< Ladebalken 0…1
    float alpha = 1.0f;
};

} // namespace fk::plugins::ui
