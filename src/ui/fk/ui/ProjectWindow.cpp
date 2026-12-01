#include "fk/ui/ProjectWindow.h"

#include "fk/plugins/i18n/LanguageSetting.h"
#include "fk/ui/StartCardContent.h"
#include "fk/ui/Theme.h"

namespace fk::ui
{

namespace
{
juce::String languageCode()
{
    const plugins::i18n::LanguageSetting setting { plugins::i18n::SharedSettings (plugins::i18n::SharedSettings::defaultFile()) };
    return plugins::i18n::toCode (setting.resolve());
}
} // namespace

ProjectWindow::ProjectWindow (const juce::String& title, UiServices services)
    : juce::DocumentWindow (title, theme::backgroundBase, juce::DocumentWindow::allButtons)
    , content (services)
    , startCard (startCardInfo (languageCode()))
{
    setUsingNativeTitleBar (true);
    setContentNonOwned (&content, true);
    setResizable (true, false);
    centreWithSize (1280, 720);
    setVisible (true);
    content.grabKeyboardFocus();

    // Über dem Inhalt, im Fenster selbst: Die Karte braucht nichts vom Projekt.
    juce::Component::addChildComponent (startCard);
    resized();
    showStartCard (true);
}

void ProjectWindow::resized()
{
    juce::DocumentWindow::resized();
    startCard.setBounds (getLocalBounds());
}

void ProjectWindow::showStartCard (bool autoClose)
{
    startCard.setInfo (startCardInfo (languageCode())); // Sprache von jetzt
    startCard.open (autoClose);
}

plugins::ui::StartCard& ProjectWindow::getStartCard() noexcept
{
    return startCard;
}

void ProjectWindow::closeButtonPressed()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

void ProjectWindow::closeProjectThen (std::function<void()> action)
{
    content.closeProjectThen (std::move (action));
}

} // namespace fk::ui
