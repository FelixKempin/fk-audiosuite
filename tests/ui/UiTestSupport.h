#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

/// Helfer für Tests, die Komponenten mit Maus und Tastatur bedienen.
namespace fk::tests::ui
{

/// Mausereignis in den Koordinaten des Ziels: position ist die aktuelle Stelle, down die des Drucks.
inline juce::MouseEvent
mouseEventIn (juce::Component& target,
              juce::Point<int> position,
              juce::Point<int> down,
              juce::ModifierKeys mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
              int numberOfClicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(),
             position.toFloat(),
             mods,
             0.0f,
             0.0f,
             0.0f,
             0.0f,
             0.0f,
             &target,
             &target,
             now,
             down.toFloat(),
             now,
             numberOfClicks,
             position != down };
}

/// Linke Maustaste zusammen mit weiteren Tasten (Alt, Shift, Strg).
inline juce::ModifierKeys leftButtonWith (int extraFlags)
{
    return juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | extraFlags);
}

/// Rechte Maustaste (Kontextmenü).
inline juce::ModifierKeys rightButton()
{
    return juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
}

/// Klick ohne Ziehen: Druck und Loslassen an derselben Stelle.
inline void click (juce::Component& target, juce::Point<int> position, juce::ModifierKeys mods = leftButtonWith (0))
{
    target.mouseDown (mouseEventIn (target, position, position, mods));
    target.mouseUp (mouseEventIn (target, position, position, mods));
}

/// Ziehen von from nach to mit einem Zwischenschritt am Ziel.
inline void
drag (juce::Component& target, juce::Point<int> from, juce::Point<int> to, juce::ModifierKeys mods = leftButtonWith (0))
{
    target.mouseDown (mouseEventIn (target, from, from, mods));
    target.mouseDrag (mouseEventIn (target, to, from, mods));
    target.mouseUp (mouseEventIn (target, to, from, mods));
}

/// Kind (beliebig tief) mit dieser Komponenten-Kennung; nullptr, wenn keins.
inline juce::Component* findById (juce::Component& root, const juce::String& id)
{
    for (auto* child : root.getChildren())
    {
        if (child->getComponentID() == id)
            return child;

        if (auto* found = findById (*child, id))
            return found;
    }

    return nullptr;
}

/// Erstes sichtbare Kind (beliebig tief), dessen Tooltip mit dem Text beginnt; nullptr, wenn keins.
inline juce::Component* findByTooltipStart (juce::Component& root, const juce::String& tooltipStart)
{
    for (auto* child : root.getChildren())
    {
        if (auto* client = dynamic_cast<juce::TooltipClient*> (child))
            if (child->isVisible() && client->getTooltip().startsWith (tooltipStart))
                return child;

        if (auto* found = findByTooltipStart (*child, tooltipStart))
            return found;
    }

    return nullptr;
}

} // namespace fk::tests::ui
