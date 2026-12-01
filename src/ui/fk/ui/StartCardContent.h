#pragma once

#include "fk/plugins/ui/StartCard.h"

namespace fk::ui
{

/// Inhalt der Startkarte der DAW: Logo der FK Audio Suite, Version und Build, Links zur Website, zum
/// Changelog, zum Quellcode und die Feedback-Adresse, darunter die Plugins mit ihren Logos und Links
/// (FK Orchestra ohne Link: noch nicht erschienen). languageCode: "de" oder "en", bestimmt die Adressen.
[[nodiscard]] plugins::ui::StartCardInfo startCardInfo (const juce::String& languageCode);

/// Adresse für Fehlerberichte und Anregungen.
inline constexpr auto feedbackMail = "report@fk-audiosuite.com";

} // namespace fk::ui
