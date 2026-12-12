#include "fk/ui/ColourPicker.h"

#include <catch2/catch_test_macros.hpp>

#include "UiTestSupport.h"

namespace uitest = fk::tests::ui;

TEST_CASE ("Farbwahl: erst Apply übernimmt die Farbe, deckend", "[ui][colour]")
{
    const juce::ScopedJuceInitialiser_GUI juce;
    int calls = 0;
    juce::Colour applied;
    fk::ui::ColourPicker picker (juce::Colour (0xff4f8cff),
                                 [&] (juce::Colour colour)
                                 {
                                     ++calls;
                                     applied = colour;
                                 });
    REQUIRE (picker.getCurrentColour() == juce::Colour (0xff4f8cff));

    // Wählen allein ändert nichts (sonst gäbe jede Mausbewegung einen Undo-Schritt).
    picker.setCurrentColour (juce::Colour (0x8012ab34));
    REQUIRE (calls == 0);

    auto* button = dynamic_cast<juce::Button*> (uitest::findByTooltipStart (picker, "Use this color"));
    REQUIRE (button != nullptr);
    button->onClick();
    REQUIRE (calls == 1);
    REQUIRE (applied == juce::Colour (0xff12ab34)); // Transparenz wird nicht übernommen
}
