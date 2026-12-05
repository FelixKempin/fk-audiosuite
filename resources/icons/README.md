# App-Icons der FK Audio Suite

Aus dem Produktlogo erzeugt (nicht von Hand ändern). Kennzeichen der FK-Onlineservices UG, nicht
unter der Lizenz des Quellcodes (siehe README.md im Wurzelordner).

| Datei | Inhalt | Wofür |
|---|---|---|
| `fk-audio-suite-16.png` … `-64.png` | nur das FK-Quadrat | Taskleiste, Menüs, Fenstertitel |
| `fk-audio-suite-128.png`, `-256.png`, `fk-audio-suite.png` (512) | das ganze Logo | Desktop, Programmübersicht |
| `fk-audio-suite.ico` | alle Größen von 16 bis 256 | Windows-Installer |

Unter 120 px Breite ist das ganze Logo nicht mehr lesbar; dort steht das Quadrat allein.
`src/app/CMakeLists.txt` gibt der .exe beide Motive (ICON_BIG, ICON_SMALL), `dist/package-linux.sh`
legt alle Größen ins AppImage, `dist/windows/fk-audio-suite.iss` nimmt die `.ico`.
