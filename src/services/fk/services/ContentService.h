#pragma once

#include "fk/core/Result.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <vector>

namespace fk::services
{

/// Ein ladbares Content-Paket (freie Sample-Bibliothek), wie es der Content-Manager anbietet.
struct ContentPackage
{
    juce::String id;
    juce::String name;
    juce::String description;
    juce::String url;       ///< ZIP-Archiv (https://, in Tests file://)
    juce::String licence;   ///< Lizenz und Urheber, steht auch in THIRD_PARTY.md
    juce::int64 sizeBytes = 0; ///< Größe des Downloads (ungefähr), für Anzeige und Platzprüfung
};

/// Ein spielbares Instrument aus einem installierten Paket: eine SFZ-Datei.
struct ContentInstrument
{
    juce::String name;      ///< Dateiname ohne Endung
    juce::String category;  ///< Unterordner im Paket (z. B. "Strings/Violin Section")
    juce::String packageId; ///< Paket-Kennung oder, bei eigenen Ordnern, "user:<Pfad>"
    juce::File sfzFile;
    juce::String library;   ///< Anzeigename der Bibliothek: Paketname oder Name des eigenen Ordners
};

/// Content-Manager (B5): lädt Pakete herunter, entpackt sie in contentFolder/<id>, entfernt sie
/// wieder und listet die SFZ-Instrumente der installierten Pakete. install() blockiert und meldet
/// Fortschritt; die Oberfläche ruft es aus einem Hintergrund-Thread, Tests direkt.
///
/// Dazu eigene Bibliotheken: beliebige Ordner mit SFZ-Dateien, die der Nutzer nennt. Sie bleiben, wo
/// sie sind; gemerkt wird nur der Pfad (contentFolder/user-libraries.json).
class ContentService final
{
public:
    explicit ContentService (juce::File contentFolder, std::vector<ContentPackage> catalog = defaultCatalog());

    /// Die mitgelieferte Liste: Salamander Grand Piano und VSCO 2 CE.
    [[nodiscard]] static std::vector<ContentPackage> defaultCatalog();

    [[nodiscard]] const std::vector<ContentPackage>& getPackages() const noexcept { return catalog; }
    [[nodiscard]] bool isInstalled (const juce::String& packageId) const;
    [[nodiscard]] juce::File getPackageFolder (const juce::String& packageId) const;

    /// Herunterladen, entpacken, als installiert markieren. progress: 0..0,9 Download, dann Entpacken.
    /// shouldCancel wird regelmäßig gefragt; true bricht ab und räumt auf.
    [[nodiscard]] core::Result<void> install (const juce::String& packageId,
                                              const std::function<void (float progress)>& progress = nullptr,
                                              const std::function<bool()>& shouldCancel = nullptr);

    [[nodiscard]] core::Result<void> remove (const juce::String& packageId);

    /// Eigene Bibliotheksordner in der Reihenfolge, in der sie hinzugefügt wurden.
    [[nodiscard]] std::vector<juce::File> getUserFolders() const;

    /// Ordner mit eigenen SFZ-Instrumenten aufnehmen. Schon in der Liste: kein Fehler.
    [[nodiscard]] core::Result<void> addUserFolder (const juce::File& folder);

    /// Ordner aus der Liste nehmen. Die Dateien auf der Platte bleiben unberührt.
    [[nodiscard]] core::Result<void> removeUserFolder (const juce::File& folder);

    /// Anzahl der SFZ-Instrumente in einem eigenen Ordner (0, wenn es ihn nicht mehr gibt).
    [[nodiscard]] int getNumInstruments (const juce::File& userFolder) const;

    /// Gehört die Kennung eines Instruments (ContentInstrument::packageId) zu einem eigenen Ordner?
    [[nodiscard]] static bool isUserLibrary (const juce::String& packageId);

    /// Alle SFZ-Instrumente: erst die installierten Pakete (nach Paket und Name), dann die eigenen
    /// Ordner in ihrer Reihenfolge (nach Name).
    [[nodiscard]] std::vector<ContentInstrument> getInstruments() const;

private:
    [[nodiscard]] const ContentPackage* find (const juce::String& packageId) const;
    [[nodiscard]] core::Result<void> storeUserFolders (const std::vector<juce::File>& folders);

    juce::File contentFolder;
    std::vector<ContentPackage> catalog;
};

} // namespace fk::services
