# Changelog

## Unveröffentlicht

- **Spurhöhe je Spur:** Die Unterkante eines Spurkopfs lässt sich ziehen; die Spur bekommt eine
  eigene Höhe (56 bis 400 Pixel), ein Doppelklick auf die Kante nimmt sie zurück. Genauso lässt
  sich die Tempolage der Signaturspur an der Unterkante höher ziehen (bis 240 Pixel), damit
  Tempoverläufe genauer zu zeichnen sind.
- **Höhe aller Spuren:** Neben den Buttons „Spuren kleiner/größer“ jetzt auch Shift+G / Shift+H,
  Alt+Mausrad und Ansicht › Spurhöhe (alle Spuren) mit Klein, Mittel, Groß. Das setzt eigene
  Höhen einzelner Spuren zurück. Alle Höhen werden mit dem Projekt gespeichert (bisher nach jedem
  Start wieder 72 Pixel); ältere Programmversionen ignorieren die Angaben.
- **Spurfarben frei wählbar:** Im Farbmenü von Spur und Ordner öffnet „Eigene Farbe...“ eine
  Farbwahl (Farbfeld, Regler, Hex-Wert); „Übernehmen“ setzt die Farbe als einen Undo-Schritt.
  Das Farbmenü des Ordners hakt die aktuelle Farbe jetzt ab wie das der Spur.
- **Tempopunkte auswählen und bearbeiten:** Ein Klick wählt einen Tempopunkt der Signaturspur aus
  (heller Ring). Entf entfernt ihn, Enter öffnet ein Zahlenfeld für das Tempo, Pfeil hoch/runter
  ändert es um 1 BPM (mit Shift um 0,1). Der Rechtsklick auf einen Tempopunkt öffnet jetzt ein
  Menü (Tempo einstellen, Rampe, Entfernen), statt ihn sofort zu löschen. Der erste Punkt bleibt;
  der Versuch, ihn zu entfernen, wird gemeldet. Ziehen und Doppelklick wie bisher.
- **Loop-Bereich entfernen:** Rechtsklick auf den Loop-Bereich im Lineal entfernt ihn (auch
  Transport › Loop-Bereich entfernen, als Tastaturbefehl belegbar). Ohne Loop-Bereich bleibt Loop
  aus: Der Loop-Button und die Taste sagen dann, dass erst ein Bereich im Lineal zu ziehen ist,
  statt dass die Wiedergabe mit einer Warnung stehen bleibt. Punch geht mit dem Bereich aus.
  Projekte, die „Loop an“ ohne Bereich gespeichert haben, öffnen mit Loop aus. Die Taste für
  Loop schaltet Punch jetzt ab wie der Button.
- **Key Editor: Noten duplizieren.** Strg+D oder der neue Button in der Werkzeugleiste des Editors
  kopiert die ausgewählten Noten direkt hinter die Auswahl (am nächsten Rasterschritt); die Kopien
  sind danach ausgewählt, sodass sich ein Muster durch Wiederholen fortsetzen lässt. Kopien, auch
  die mit Alt+Ziehen, behalten jetzt die Spielweise ihrer Vorlage.
- **Startkarte:** Beim Start liegt eine Karte über dem Fenster: Logo, Version und Build, Links zur
  Website, zum Changelog und zum Quellcode, die Feedback-Adresse `report@fk-audiosuite.com` und
  darunter FK Rig, FK Grand, FK Drums und FK Wave mit Logo und Link (Deutsch oder Englisch nach der
  eingestellten Sprache), FK Orchestra als „Coming soon“. Sie blendet nach dem Ladebalken aus; die
  Maus auf der Karte hält sie offen. Dieselbe Karte (`fk::plugins::ui::StartCard` im Fundament)
  zeigen die Plugins mit ihrem Inhalt.
- **Plugin-Menü:** Gruppe „FK Plugins“ ganz oben mit FK Rig, FK Drums, FK Grand und FK Wave statt
  nur unter dem Hersteller. Liegt ein Plugin mehrfach vor (mitgeliefert und selbst installiert),
  steht dort die neueste Version; alle Fassungen bleiben unter „By vendor“ und im Plugin-Manager.
- **Marken:** README und `resources/brand/README.md` halten fest, dass Namen und Logos nicht unter
  der GPL stehen (GPLv3 § 7 Buchstabe e).
- **PanelView: bündige Reihen füllen die Fläche** (`src/plugins/fk/plugins/ui/PanelView`): Mit `setJustified (true)` strecken sich die Reihen bis zur rechten Kante der Komponente, wenn sie breiter ist als der Inhalt braucht (`planLayout (fillWidth)`). Umbruch und bevorzugte Größe bleiben, wie sie waren; ohne `setJustified` ändert sich nichts.
- **Content-Manager unter Linux:** Bibliotheken lassen sich wieder herunterladen. Die Linux-Fassung
  konnte kein HTTPS und brach jeden Download sofort ab; dasselbe betraf die Update-Prüfung.
  Sie nutzt jetzt die libcurl des Systems.
- **Eigene Bibliotheken:** Der Content-Manager nimmt Ordner mit eigenen SFZ-Instrumenten auf.
  Sie erscheinen unter Spur > Instrument aus Bibliothek und im Instrumenten-Browser; die Dateien
  bleiben, wo sie sind.

## 0.7.1 beta (2026-10-28)

- **FK Rig Lite 1.1.0 mitgeliefert:** deutlich besserer Klang der Amps (Tweed 59, British 800),
  Presets wechseln die Effektkette jetzt richtig, Pedal-Beschriftungen überlappen nicht mehr.
- **About:** nennt die Marken VST und, unter Windows, ASIO (Steinberg Media Technologies GmbH).

## 0.7.0 beta (unveröffentlicht)

Erste Version mit öffentlichem Quellcode (GPLv3). Frühere Betas (0.5, 0.6) waren nur als Programm
verteilt und sind zurückgezogen; dieser Stand ersetzt sie.

Was die DAW kann:

- **Projekt und Transport:** Anlegen, Öffnen, Speichern, automatische Sicherung, Vorlagen, Undo/Redo
  mit Verlauf, Loop, Punch, Pre- und Post-Roll, Metronom, Vorzähler, Signaturspur (Tempo mit Rampen,
  Taktart, Tonart), Marker.
- **Spuren:** Audio-, Instrumenten-, MIDI-, Gruppen-, FX- und Ordnerspuren, Racks mit Multi-Output,
  Track Bake.
- **Aufnahme:** Mehrkanal, Mono/Stereo, Monitoring, Takes und Comping, retrospektive MIDI-Aufnahme.
- **Audio-Editing:** Werkzeuge mit Raster, Crossfades, Clip-Gain, Lasso und Bereichswerkzeug,
  Time-Stretch und Pitch-Shift, Sample-Editor, Import per Drag-and-drop (WAV, FLAC, OGG, MP3).
- **MIDI:** Key-, Drum- und Listen-Editor, Controller-Lanes, Akkorde, Quantisieren mit Groove,
  Step-Eingabe, MIDI-Inserts, Spielweisen und Expression Maps, MIDI-Import und -Export.
- **Mixer und Automation:** MixConsole, Inspector, Inserts, Sends, Sidechain, Direct Outs,
  Automation mit Read/Touch/Latch/Write, MIDI Learn.
- **Plugins:** VST3- und LV2-Scan im eigenen Prozess, Latenzausgleich, Plugin-Manager; eigene
  Effekte und Instrumente (Gain, Trim, EQ, Compressor, Limiter, Gate, Reverb, Delay, Distortion,
  FK Synth, FK Sampler mit SFZ).
- **Export:** Mixdown und Stems als WAV, FLAC, OGG und MP3; MIDI.
- **Content und Browser:** Content-Manager für freie Bibliotheken, Instrumenten- und Medien-Browser.
- **Sprache:** Englisch und Deutsch, Wahl gilt für alle FK-Programme.
- **Plattformen:** Linux (AppImage, ab glibc 2.35) und Windows (Installer und Zip; WASAPI,
  DirectSound und ASIO).
- **Mitgeliefert:** FK Rig Lite als separates VST3-Plugin (nicht Teil dieses Quellcodes).

Neu gegenüber 0.6:

- **ASIO unter Windows** in jedem Build; die ASIO-Header kommen mit JUCE (GPLv3), der Schalter
  `FK_ASIO_SDK_DIR` entfällt.
- **Quellcode aufgeteilt:** Dieses Repo enthält nur noch, was die DAW selbst braucht.
  `dist/check-open-source.sh` prüft das in der CI und vor jedem Release.
- **Mitgelieferte Plugins als fertige Release-Pakete:** `dist/bundled-plugins.lock` nennt Paket und
  SHA-256, `dist/fetch-plugins.sh`/`.ps1` laden und prüfen sie. Der Release-Workflow braucht damit
  keinen Zugriff auf ein privates Repo mehr.
