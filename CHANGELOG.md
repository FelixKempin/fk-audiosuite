# Changelog

## Unveröffentlicht

- **Mixer wählt die Spur aus:** Ein Klick in einen Kanalzug der MixConsole (auch auf Fader oder Knopf) wählt die
  Spur im Arrangement aus und rollt sie ins Bild; der Inspector folgt. Umgekehrt ist der Kanalzug der ausgewählten
  Spur umrandet und rollt in der MixConsole ins Bild.
- **Alle Effekte auf einmal umgehen:** Knopf **FX** im Kanalzug (leuchtet, solange ein Insert arbeitet), dazu
  **Alle Effekte umgehen / einschalten** im Kontextmenü des Spurkopfs und, für alle Spuren eines Ordners samt
  Unterordnern, im Kontextmenü des Ordners. Instrumente bleiben an, gebackene Inserts unverändert; ein Undo-Schritt.
- **Regler für die Spurhöhe:** zwischen den Knöpfen Spuren kleiner/größer in der Werkzeugleiste, stufenlos von 56
  bis 240 Pixel (bisher höchstens 160).
- **Ordner im Key Editor:** Der Klaviatur-Knopf im Ordnerkopf öffnet alle MIDI-Clips des Ordners als Layer. Das
  Feld **Layer** wählt die Spur, die bearbeitet wird; die Noten der anderen stehen halb durchsichtig in ihrer
  Spurfarbe dahinter.
- **Ordnerzeile zeigt den Inhalt:** MIDI-Spuren liegen als Noten übereinander (Farbe = Spur, Höhe = Tonhöhe),
  Audiospuren darunter als schmale Zeilen untereinander. So bleibt auch ein zugeklappter Ordner lesbar.
- **Startpunkte für neue Projekte:** **Neu** bietet **Orchester (Tutti)**, **Streichorchester**, **Band** und
  **Singer-Songwriter** an. Sie werden beim Anlegen mit den installierten Plugins aufgebaut (FK Orchestra, FK Drums,
  FK Rig, FK Grand): Ordner und Bus je Sektion, Panorama nach Sitzordnung, Expression Maps, Dopplungen für Gitarren
  und Gesang, Hall und Delay über Sends. `--write-factory-templates <Ordner>` schreibt sie als Vorlagendateien.
- **Expression Maps für FK Orchestra:** zu den Streichern kommen Holzbläser, Blechbläser und Pauken.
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

## 0.8.1 beta (2026-12-05)

- **Neues App-Icon:** Die FK Audio Suite trägt jetzt das Markenlogo statt des Platzhalters: unter Windows .exe,
  Startmenü, Desktop-Verknüpfung und Installer, unter Linux das AppImage. In kleinen Größen (bis 64 px) steht nur
  das FK-Quadrat, ab 128 px das ganze Logo (`resources/icons/README.md`).
- **Mitgelieferte Plugins:** FK Rig 1.3.1, FK Drums 1.0.1, FK Grand 1.1.1 und FK Wave 1.0.1. Neu daran ist nur das
  eigene App-Icon der Standalone-Programme; Klang und Bedienung sind unverändert.

## 0.8.0 beta (2026-12-05)

- **Mitgelieferte Plugins:** FK Rig 1.3.0, FK Drums 1.0.0, FK Grand 1.1.0 und FK Wave 1.0.0 (jeweils mit der 3D-Ansicht)
  statt nur FK Rig 1.1.0 (`dist/bundled-plugins.lock`). Ohne Lizenzschlüssel laufen sie als Lite.
- **FK Clipper (neu):** kappt Spitzen an einer Kennlinie von hart bis weich (Softness), mit Eingangs-
  und Ausgangspegel, Ceiling, Anzeige der Kappung und Oversampling (aus, 2-, 4-, 8-fach). Die Latenz
  ist bei jeder Stufe gleich (43 Samples).
- **FK Tube Compressor (neu):** regelt nach Lautheit (Effektivwert) mit breitem Knie und
  programmabhängigem Release, dahinter eine Röhrenstufe mit **Drive** und **Character**; Mix,
  Sidechain mit Hochpass im Messweg. Feste Latenz von 35 Samples.
- **FK Multiband Compressor (neu):** vier Bänder mit je Threshold, Ratio, Attack, Release, Gain,
  Solo und Bypass, drei Trennfrequenzen (Linkwitz-Riley), Sidechain je Band, keine Latenz.
- **FK Mass (neu):** der MASS-Regler aus FK Wave als eigenes Plugin: macht eine Spur dichter und
  größer, bei 0 % bitgleich, keine Latenz. Der Algorithmus (`dynamics::MassStage`) liegt damit
  offen im Fundament.
- **FK EQ:** jetzt acht Bänder statt vier, je Band Typ (Bell, Low Shelf, High Shelf, Notch),
  Stereo/Mid/Side und Ein-Schalter; Hochpass und neuer Tiefpass mit 12, 24 oder 48 dB je Oktave;
  Ausgangspegel. Die Regler des gewählten Bandes stehen in einer Bandleiste, ein Klick auf einen
  Griff über dem Spektrum wählt das Band. Die früheren Bänder sind jetzt Band 2, 4, 6 und 8 mit
  unveränderten Parameter-IDs und Werkstypen: alte Projekte klingen wie bisher.
- **FK Graphic EQ 10 und FK Graphic EQ 30 (neu):** Oktav- bzw. Terzbänder mit Fadern (±12 dB);
  quer über die Fader ziehen malt eine Kurve, Doppelklick setzt ein Band zurück, **Flat** alle.
- **FK Reverb:** neuer Hall mit Raumprofilen **Room, Chamber, Hall, Cathedral, Plate, Ambience**:
  frühe Reflexionen je Profil (**Early / Late**), Nachhall aus 16 Leitungen, **Bass Decay**
  (Nachhallzeit des Basses getrennt), **High Cut**, **Ducking**, **Freeze**, Eingang stereo.
  13 Werks-Programme (Drum Room bis Cathedral). Das Profil **Classic** ist der frühere Hall;
  Projekte von vor den Profilen laden damit und klingen unverändert.
- **FK Delay:** neu **R Time** (rechte Zeit als Anteil der linken), **Mod Depth/Rate** und
  **Ducking**.
- **FK Tube Delay (neu):** Bandecho mit Röhre in der Rückkopplung (bis 110 %, schaukelt sich auf
  und bleibt begrenzt), **Tone**, **Wow & Flutter**, Tempo-Sync.
- **FK Stereo Enhancer (neu):** **Width** (0 bis 200 %), **Bass Mono**, **Enhance** (Breite für
  schmale Quellen, verschwindet in Mono vollständig), Anzeige der Korrelation.
- **Neue Modulationseffekte:** **FK Chorus** (drei Stimmen je Kanal), **FK Flanger** (mit
  Rückkopplung, auch negativ), **FK Phaser** (4 bis 12 Stufen), **FK Tremolo** (Sinus, Dreieck,
  Rechteck; Auto-Pan; Tempo-Sync), **FK Auto Filter** (Tief-, Band-, Hochpass mit LFO und
  Hüllkurve, Tempo-Sync) und **FK Bitcrusher** (Bits und Abtastrate).
- **Neue Werkzeuge:** **FK De-Esser** (senkt nur den oberen Teil, mit Listen), **FK Transient
  Shaper** (Attack und Sustain getrennt), **FK Tape** (Bandsättigung mit Bias, Head Bump, Tone;
  41 Samples Latenz), **FK Tuner** (Stimmgerät mit Kammerton und Mute) und **FK Meter**
  (Spektrum, Lautheit M/S/I in LUFS nach BS.1770, True Peak, Korrelation).
- **Dritte Welle:** **FK Expander** (mit Sidechain), **FK Dynamic EQ** (vier Bänder, Gain je
  nach Pegel im Band), **FK Rotary** (Horn und Trommel mit eigener Trägheit, Röhrenstufe),
  **FK Pitch Shifter** (ohne Latenz; rastet bei Einzeltönen auf die Periode ein),
  **FK Channel Strip** (Gate, Kompressor, EQ, Sättigung, Limiter; 5 ms Latenz),
  **FK Convolution Reverb** (Impulsantwort aus WAV/AIFF/FLAC, wird mit dem Projekt gespeichert;
  es liegen keine Impulsantworten bei) und **FK Test Generator** (Sinus, weißes und rosa
  Rauschen, Sweep).
- **FK Limiter:** neue Regler **Input** (bis +24 dB in den Limiter), **Auto Release** (zwei
  Release-Stufen, dichte Stellen werden länger gehalten) und **True Peak** (misst zwischen den
  Samples, bei neuen Instanzen an; Projekte von vor True Peak laden ohne). Die Absenkung kommt jetzt als Rampe über die Vorausschau statt
  als Sprung: weniger Verzerrung, der Klang bestehender Projekte ändert sich dadurch leicht.
- **FK Compressor:** neue Regler **Lookahead** (0 bis 10 ms, meldet die Latenz), **SC High Pass**
  (Hochpass nur im Messweg), **Auto Makeup** und **Mix** (Parallelkompression). Die Oberfläche hat
  einen eigenen Abschnitt Sidechain.
- **Fundament `fk::dsp` (neu):** `nonlinear::HalfbandOversampler` (Halbband-Kaskade, 2/4/8-fach,
  ganzzahlige Latenz), `nonlinear::TubeStage` (Triodenkennlinie mit wanderndem Arbeitspunkt),
  `nonlinear::Clipper`, `filters::BandSplitter` (Linkwitz-Riley vierter Ordnung, 2 bis 4 Bänder),
  `analysis::TruePeakMeter` (vierfache Interpolation), `dynamics::SlidingMaximum`,
  `dynamics::TubeCompressor`, `dynamics::MultibandCompressor`, `dynamics::MassStage`,
  `filters::ParametricEq`, `filters::GraphicEq`, `reverb::RoomReverb`, `delay::TubeDelay`,
  `spatial::StereoEnhancer`, `modulation::Lfo`, `Chorus`, `Phaser`, `Tremolo`, `filters::AutoFilter`,
  `nonlinear::Bitcrusher`, `nonlinear::TapeSaturation`, `dynamics::DeEsser`,
  `dynamics::TransientShaper`, `dynamics::Expander`, `filters::DynamicEq`,
  `modulation::RotarySpeaker`, `pitch::PitchShifter`, `generators::SignalGenerator`,
  `analysis::PitchTracker`, `analysis::estimatePitch`, `analysis::LoudnessMeter`;
  `delay::StereoDelay` mit rechter Zeit, Modulation und Ducking; `Biquad` kennt
  den Allpass.
- **Werks-Presets für alle Plugins (neu):** Jedes eingebaute Plugin außer FK Meter, FK Sampler und
  FK Trim bringt 3 bis 12 Presets mit (`plugins::factoryPresetsFor`, `FactoryPresets.cpp`); FK Reverb
  behält seine 13 Programme. Auswahl oben rechts im Plugin-Fenster (**Presets**) und wie bisher im
  Menü des Insert-Slots. Programm 0 „Default“ stellt den Normalzustand her; der Schalter für den
  externen Sidechain bleibt unberührt.
- **Grafiken in den Plugins (neu):** FK Multiband Compressor zeigt das Spektrum mit den vier Bändern,
  ziehbaren Trennlinien und Schwellen und der Absenkung je Band; FK Dynamic EQ und FK Channel Strip
  zeigen Spektrum, Kurve und Griffe wie der FK EQ. Limiter, Gate, De-Esser und Mass zeigen den
  Pegelverlauf mit Regelung, Delay und Tube Delay die Echos, Reverb das Ausklingen, Chorus, Flanger,
  Phaser und Tremolo die Modulation, dazu Auto Filter, Bitcrusher, Rotary, Pitch Shifter,
  Transient Shaper, Stereo Enhancer und Test Generator je eine eigene Anzeige. In den Anzeigen lässt
  sich direkt ziehen (`ui::ParamScene`, `ui::SpectrumCurveView`, `MultibandView`).
- **Key-Editor: Noten duplizieren und einfügen.** Strg+D setzt Kopien der Auswahl direkt dahinter,
  Strg+C, Strg+X und Strg+V kopieren, schneiden aus und fügen an der Abspielposition ein.
- **Lineal in Sample-Editor und Key-Editor (neu):** Über Wellenform und Notenraster liegen Takte
  (mit Nummern) und Projektzeit. Die Abspielposition läuft als Strich mit, auch im Stand, und lässt
  sich im Lineal klicken und ziehen (`ui::EditorRuler`).
- **Tonhöhen-Ansicht: Vorhören.** Mit dem Lautsprecher-Knopf (Vorgabe an) klingt eine Note beim
  Anklicken und nach jeder Änderung, allein und ohne die Effekte der Spur.
- **Sample-Editor: Warp (neu).** Ansicht **Warp** heftet Stellen der Aufnahme mit Markern an neue
  Zeiten: Doppelklick setzt oder entfernt einen Marker, Ziehen verschiebt ihn, das Stück dazwischen
  wird gestreckt oder gestaucht (höchstens vierfach), die Tonhöhe bleibt. **Find attacks** zeigt die
  Einschwinger, **Quantize audio** zieht sie mit einstellbarer Stärke zum Raster des Projekts
  (1/4 bis 1/32, Triolen). Jede Änderung ist ein Undo-Schritt.
- **Sample-Editor: Tonhöhe (neu).** Ansicht **Pitch** zerlegt eine einstimmige Aufnahme in Noten
  über einer Klaviatur. Noten lassen sich hoch- und herunterziehen (Halbtöne, mit Umschalt frei),
  per Doppelklick auf den Halbton setzen und je Note einstellen: Tonhöhe quantisieren, Kurve
  geradeziehen (Anfang und Ende getrennt ausnehmbar), Anfang und Ende kippen, glätten, Formanten,
  Lautstärke. Gerechnet wird immer vom Original aus; jede Note bleibt später änderbar.
  Grenzen: nur einstimmiges Material, höchstens 20 Minuten je Datei; die Analyse blockiert die
  Oberfläche einige Sekunden je Minute Audio.
- **Behoben: Bearbeitungen im Sample-Editor löschten die vorherige Audiodatei.** Das
  Temp-Verzeichnis der Engine war der Ordner `Audio/` des Projekts. Die Engine räumt dort die
  zuletzt gespielte Datei eines Clips weg, sobald der Clip auf eine andere Datei zeigt; nach Stille,
  Normalisieren usw. war deshalb die Datei davor (auch die Originalaufnahme) gelöscht, und Undo
  zeigte ins Leere. Das Temp-Verzeichnis ist jetzt `Audio/Cache/`; Aufnahmen landen weiter in
  `Audio/`. Bake-Dateien (`trackFreeze_….freeze`) liegen damit in `Audio/Cache/`; die aus älteren
  Projekten ziehen beim Öffnen dorthin um.
- **Sample-Editor:** Verbogene Clips lassen sich nicht im Material bearbeiten (erst Warp entfernen).
  Eine Materialbearbeitung macht eine Tonhöhenbearbeitung fest: Die neue Datei enthält sie, die
  Angaben im Clip entfallen.
- **`services::AudioEditService` (neu):** Einschwinger eines Audio-Clips
  finden, Warp-Marker setzen und entfernen (Tracktion WarpTime), Audio quantisieren; Tonhöhe:
  Noten erkennen, je Note bearbeiten und anwenden. Angewandt wird immer auf die Originaldatei;
  das Ergebnis kommt als neue Datei nach Audio/, Original und Einstellungen stehen im Clip
  (`fkPitchSource`, `fkPitchEdits`), jede Änderung ist ein Undo-Schritt.
- **Rechenkern für die Clipbearbeitung:** `analysis::detectOnsets`
  (Einschwinger finden), `warp::WarpMap` und `warp::quantizeOnsets` (Warp-Marker, Audio
  quantisieren), `pitch::analysePitch` (Tonhöhenkurve), `pitch::segmentNotes` (Noten),
  `pitch::computeCorrection` (je Note: verschieben, quantisieren, geradeziehen mit ausgenommenem
  Anfang und Ende, kippen, glätten, Formanten, Lautstärke; Übergänge zwischen Noten gleiten) und
  `pitch::psolaShift` (Tonhöhe ändern bei gleicher Länge und Klangfarbe).
- **UI-Kit:** Schalter sind so breit wie ihr Name (bisher abgeschnitten, z. B. „Ext. …“) und nehmen
  wie Regler einen eigenen Anzeigenamen an (`ui::namedKnob`), Auswahllisten ebenso. Eine Szene
  kann angeben, welche Parameter sie selbst bedient (`Section::sceneParameterIds`).
- **`InternalPlugin::stateRestored`:** Ein Plugin erfährt beim Laden, welche Parameter im
  gespeicherten Zustand standen, und kann neu hinzugekommene so setzen, dass alte Projekte klingen
  wie zuvor.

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
