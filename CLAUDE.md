# RLCD42 Signal K – Hinweise für Claude Code

Firmware für das Waveshare ESP32-S3-RLCD-4.2 (4,2" reflektives LCD, ST7305, 400 × 300).
Zeigt Werte eines Signal-K-Servers (OpenPlotter auf Raspberry Pi an Bord) über WLAN an.
Die Seitenlayouts stammen aus dem OBP60-V2-Projekt (Open Boat Projects, GPL-2.0).
Kommunikation mit dem Nutzer auf Deutsch.

## Stand

- Version 0.1.0. Seiten, Signal-K-Auswertung, Tastenlogik und Weboberfläche wurden auf einem
  Linux-PC im Simulator gebaut und getestet (`tools/sim`).
- **Für den ESP32 wurde die Firmware noch nie kompiliert und nie auf dem Board gestartet.**
  Der erste Bau mit PlatformIO ist die erste Aufgabe. Fehler sind zu erwarten in:
  `src/main.cpp`, `src/WebUI.cpp`, `src/SkClient.cpp`, `src/RlcdPanel.cpp`, `src/Buttons.h`.

## Umgebung (Windows)

- Shell: PowerShell. `&&` nicht verwenden, Befehle einzeln ausführen.
- PlatformIO ist über die VS-Code-Erweiterung installiert und **nicht** im PATH:
  `C:\Users\bicks\.platformio\penv\Scripts\pio.exe`
  - Bauen: `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run`
  - Flashen: `... pio.exe run -t upload` (Board per USB-C; COM-Port wird automatisch gefunden)
  - Log: `... pio.exe device monitor` (blockiert; vor einem Upload beenden)
- Klappt der Upload nicht („Failed to connect“): Nutzer bitten, BOOT gedrückt zu halten,
  mit PWR neu einzuschalten und BOOT loszulassen.
- Der Simulator in `tools/sim` braucht Linux/g++ (bash-Skripte). Unter Windows nur mit WSL nutzbar;
  nicht ohne Rückfrage versuchen einzurichten.

## Hardware (laut Waveshare-Wiki)

| Funktion | GPIO |
| --- | --- |
| LCD SCK / MOSI / DC / CS / RST | 11 / 12 / 5 / 40 / 41 |
| Taste KEY / BOOT | 18 / 0 (aktiv low; BOOT beim Einschalten = Download-Modus) |
| I²C (SHTC3 0x70, RTC PCF85063) | SDA 13 / SCL 14 |
| Akkuspannung (Teiler 1:3) | 4 |
| Frei auf der Buchsenleiste 2 × 8 | 17, 43 (U0TXD), 44 (U0RXD) |

ESP32-S3-WROOM-1-N16R8: 16 MB Flash, 8 MB Octal-PSRAM. Display nie mechanisch belasten.

## Aufbau

- `src/main.cpp` – Start, WLAN mit eigenem Access Point als Rückfallebene, Board-Sensoren
- `src/RlcdPanel.*` – ST7305-Treiber (Init-Sequenz nach Waveshare-Beispiel, ungetestet)
- `src/Buttons.h` – Tastenabfrage kurz/lang in eigener Task
- `src/SkClient.*` – WebSocket zum Signal-K-Server in eigener Task
- `src/SkValues.*` – Pfadzuordnung, Delta-Auswertung, Abo-Nachricht (thread-sicher)
- `src/PageManager.*` – Seiten aufbauen, zeichnen, Navigation; `src/PageSystemSK.cpp` Systemseite
- `src/AppConfig.*` – Konfiguration als JSON (`/config.json` auf LittleFS)
- `src/WebUI.*` – Webserver; Oberfläche in `web/index.html`
- `lib/obp60/` – OBP60-Seiten und Hilfsfunktionen; Herkunft in `lib/obp60/UPSTREAM.md`

## Regeln

- **Die unverändert übernommenen OBP60-Dateien nicht ändern** (alle `Page*.cpp` außer
  `PageSkyView.cpp`, `OBP60Formatter.cpp`, `OBPcharts.*`, `OBPDataOperations.*`,
  `OBPRingBuffer.tpp`, `movingAvg.*`, `Graphics.*`, `fonts/`, `images/`).
  Kompilierfehler dort über die Ersatz-Header lösen (`GwApi.h`, `OBP60Extensions.h`,
  `GwSynchronized.h` usw.) oder in `src/`. Jede Änderung an `lib/obp60` in `UPSTREAM.md` vermerken.
- Nach Änderungen an `web/index.html`: `python tools/embed_html.py` ausführen
  (erzeugt `src/web_index.h`).
- Nach jedem erfolgreichen Schritt mit aussagekräftiger Nachricht committen.
- Dateien, die an den Nutzer gehen (Zip usw.), mit Datum/Uhrzeit im Namen:
  `name-YYYY-MM-DD-HHMM.ext`.
- Das Boot hat einen Aluminiumrumpf: keine Vorschläge, die eine leitende Verbindung zwischen
  Gerät und Rumpf oder eine zweite Masseverbindung zum Bordnetz herstellen.

## Offene Punkte nach dem ersten Bau

1. Display: Bild richtig herum? Nicht negativ? Pixelzuordnung in `RlcdPanel::show()` prüfen.
   Bei Problemen mit dem Arduino-Beispiel von Waveshare vergleichen
   (https://github.com/waveshareteam/ESP32-S3-RLCD-4.2).
2. Tasten KEY/BOOT, WLAN, Signal-K-Verbindung (Systemseite: BOOT lang).
3. Geplant: Streiflicht (PWM auf GPIO17) und externe Taster auf GPIO44/43 für das
   wasserdichte Gehäuse.
