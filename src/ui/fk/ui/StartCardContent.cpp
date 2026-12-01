#include "fk/ui/StartCardContent.h"

#include "FkBrand.h"
#include "fk/core/BuildInfo.h"

namespace fk::ui
{

namespace
{
juce::Image image (const char* data, int size)
{
    return juce::ImageCache::getFromMemory (data, size);
}
} // namespace

plugins::ui::StartCardInfo startCardInfo (const juce::String& languageCode)
{
    const juce::String site = juce::String (core::buildInfo::websiteUrl) + "/" + languageCode + "/";
    const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    plugins::ui::StartCardInfo info;
    info.logo = image (FkBrand::fk_audiosuite_png, FkBrand::fk_audiosuite_pngSize);
    info.colour = juce::Colour (0xff0072ec); // FK Audio Suite, Brand-Kit
    info.title = "FK Audio Suite";
    info.tagline = TRANS ("The free, open DAW for Linux and Windows");
    info.build = juce::String (core::buildInfo::version) + " " + core::buildInfo::channel + dot + core::buildInfo::gitSha + dot + core::buildInfo::buildDate + dot
                 + core::buildInfo::platform;
    const juce::String subject = juce::URL::addEscapeChars (juce::String ("FK Audio Suite ") + core::buildInfo::version + " (" + core::buildInfo::gitSha + ", "
                                                                + core::buildInfo::platform + ")",
                                                            true);
    info.links = { { TRANS ("Website and manual"), site + "daw/" },
                   { TRANS ("What is new: changelog"), site + "changelog/daw/" },
                   { TRANS ("Report a bug or an idea") + ": " + feedbackMail, juce::String ("mailto:") + feedbackMail + "?subject=" + subject },
                   { TRANS ("Source code (GPLv3) on GitHub"), "https://github.com/FelixKempin/fk-audiosuite" } };
    info.familyTitle = TRANS ("The FK plugins - Lite versions are included");
    info.family = { { "FK Rig", TRANS ("Amps and effects"), site + "fk-rig/", image (FkBrand::fk_rig_png, FkBrand::fk_rig_pngSize) },
                    { "FK Grand", TRANS ("Piano"), site + "fk-grand/", image (FkBrand::fk_grand_png, FkBrand::fk_grand_pngSize) },
                    { "FK Drums", TRANS ("Drum kit"), site + "fk-drums/", image (FkBrand::fk_drums_png, FkBrand::fk_drums_pngSize) },
                    { "FK Wave", TRANS ("Synthesizer"), site + "fk-wave/", image (FkBrand::fk_wave_png, FkBrand::fk_wave_pngSize) },
                    { "FK Orchestra", TRANS ("Coming soon"), {}, image (FkBrand::fk_orchestra_png, FkBrand::fk_orchestra_pngSize) } };
    info.legal = juce::String::fromUTF8 ("\xc2\xa9 2026 FK-Onlineservices UG (haftungsbeschr\xc3\xa4nkt)");
    info.loadingText = TRANS ("Loading...");
    info.continueText = TRANS ("Click anywhere to continue");
    return info;
}

} // namespace fk::ui
