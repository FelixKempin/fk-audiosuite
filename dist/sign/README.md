# Signieren der Windows-Programme (`dist/sign`)

Eine Komponente für alle FK-Produkte: DAW, Plugins, Spiele, künftige Programme. Sie liegt hier im
öffentlichen Repo, weil jedes Produkt dieses Repo beim Bauen ohnehin auscheckt und weil in ihr kein
Geheimnis steckt: Wer signieren darf, entscheidet allein Azure (Rolle an genau einer Anmeldung, die
nur bestimmte Repos und Environments bekommen). Einrichtung des Kontos, Kosten, Pausieren und
Notfall: `FK-Onlinecenter/docs/operations/code-signing.md`.

| Datei | Zweck |
|---|---|
| `fksign.py` | Regeln lesen, Dateien finden, signieren, prüfen, Bericht schreiben (nur Standardbibliothek) |
| `policy.json` | Signierregeln je Reife (Track) und Produkt, Schalter `enforce` |
| `../windows/sign.ps1` | Brücke für die Pack-Skripte: `Invoke-FkSign`, `Complete-FkSign`, `Get-FkSignInnoArgs` |
| `tests/test_fksign.py` | Tests, auch mit echter Signatur (osslsigncode, Testzertifikat) |

## Ablauf in einem Windows-Build

1. Bauen und testen (unverändert).
2. `Invoke-FkSign <Stage-Ordner>`: findet alle Programme am Inhalt (`.exe`, `.dll`, das Binary im
   `.vst3`-Bundle unter `Contents\x86_64-win`; nie den Ordner, nie ein Zip), lässt gültig signierte
   Dateien Dritter und bereits von uns signierte Dateien in Ruhe, signiert den Rest in einem Aufruf
   und prüft jede Signatur (gültig, unser Herausgeber, Zeitstempel).
3. Zip und Installer bauen. Inno Setup signiert über `Get-FkSignInnoArgs` auch den Deinstaller.
4. `Invoke-FkSign <setup.exe>`.
5. `Complete-FkSign`: Schlussprüfung der fertigen Pakete, so wie sie heruntergeladen werden (auch
   die Programme im Zip), SHA-256 der Pakete, Bericht `<produkt>-<version>-windows.signing.json`.
6. Prüfsummen und Manifeste; im Manifest steht `signature.state` aus der Schlussprüfung.
7. Der Bericht hängt mit den Paketen am Lauf; `fk-release/publish.sh` meldet ihn an fk-licensing
   (Seite „Signierung“). Dort wird ein Windows-Release ohne Signatur nicht veröffentlicht, sobald die
   Pflicht eingeschaltet ist.

Linux-Dateien werden nie angefasst: Die Komponente wird nur aus den Windows-Pack-Skripten gerufen
und erkennt ELF, AppImage und Archive als nicht signierbar.

## Regeln (`policy.json`)

| Reife | Vorgabe |
|---|---|
| `dev` (lokaler Build ohne `FK_RELEASE_CHANNEL`) | aus |
| `internal` | freiwillig |
| `alpha`, `beta`, `early-access`, `stable`, `hotfix` | Pflicht |

Je Produkt abweichend: `"products": {"fk-rig": {"enabled": false}}` oder
`{"tracks": {"beta": "optional"}}`.

**Einführung:** `enforce` ist `false`. „Pflicht“ heißt dann: Es wird signiert, wenn es geht; ein
Fehler steht als Warnung im Lauf und im Bericht (`result: unsigned`), das Release läuft wie bisher
unsigniert weiter. Erst mit `FK_SIGN_ENFORCE=1` (Variable des Repos) oder `enforce: true` gilt:
**keine gültige Signatur, kein Windows-Release** – der Lauf bricht ab, es entsteht kein Artefakt.

## Einstellungen

Variablen des Repos (Settings → Secrets and variables → Actions → Variables), keine Secrets:

| Variable | Wert |
|---|---|
| `FK_SIGN_ENDPOINT` | Adresse der Region, z. B. `https://weu.codesigning.azure.net`. Leer: nicht eingerichtet |
| `FK_SIGN_ACCOUNT` | Name des Artifact-Signing-Kontos |
| `FK_SIGN_PROFILE` | Name des Zertifikatprofils |
| `FK_SIGN_PUBLISHER` | Name im Zertifikat (CN), wie in der Identitätsprüfung bestätigt |
| `FK_SIGN_TENANT_ID`, `FK_SIGN_CLIENT_ID` | Kennungen der App-Registrierung „nur signieren“ |
| `FK_SIGN_ENFORCE` | `1`: Pflicht eingeschaltet |
| `FK_SIGN_DLIB_VERSION` | feste Version von `Microsoft.ArtifactSigning.Client` (nach dem ersten Lauf eintragen) |

Für einen Lauf von Hand: `FK_SIGN_MODE=off|optional|required` übersteuert die Regeln.

Anmeldung: Der Workflow gibt dem Schritt die Adresse für das OIDC-Token des Jobs; `fksign.py` meldet
`az` damit unmittelbar vor dem Signieren an (`az login --federated-token`). Es gibt kein gespeichertes
Kennwort. Azure nimmt das Token nur von den eingetragenen Repos im Environment `signing` an.

## Anbieter wechseln

Ein Anbieter ist eine Klasse in `fksign.py` mit `configured()` und `sign(files)`, eingetragen in
`PROVIDERS`, gewählt mit `FK_SIGN_PROVIDER`. Vorhanden:

- `azure-artifact-signing`: Windows mit SignTool und Microsofts Dlib (der unterstützte Weg), sonst
  mit jsign (`TRUSTEDSIGNING`) für einen Build unter Linux. Der jsign-Weg ist gebaut, aber nie gegen
  ein echtes Konto gelaufen.
- `pkcs12`: Zertifikatsdatei mit osslsigncode – für Testläufe mit selbst erzeugtem Zertifikat.

Regeln, Dateisuche, Prüfung, Bericht und fk-licensing kennen den Anbieter nicht.

## Von Hand

```
python dist/sign/fksign.py status                 # eingerichtet? Pflicht an?
python dist/sign/fksign.py plan <ordner>          # was würde signiert
python -m unittest discover -s dist/sign/tests    # Tests
```

## Ein neues Produkt

Nichts zu entwickeln. Ein Plugin nach der Vorlage (`fk-audio-baseline/template`) bringt alles mit.
Ein Produkt mit eigenem Pack-Skript bindet `dist\windows\sign.ps1` ein und ruft die drei Funktionen
an denselben Stellen wie `dist/package-windows.ps1` hier. Danach das Repo für die Anmeldung
eintragen: `fk-release/sign/azure.sh repo <owner/repo>`.
