# RLCD42 Signal K – Hinweise für Claude Code

Firmware für das Waveshare ESP32-S3-RLCD-4.2 (4,2" reflektives LCD, ST7305, 400 × 300).
Zeigt Werte eines Signal-K-Servers (OpenPlotter auf Raspberry Pi an Bord) über WLAN an.
Die Seitenlayouts stammen aus dem OBP60-V2-Projekt (Open Boat Projects, GPL-2.0).
Kommunikation mit dem Nutzer auf Deutsch.

## Stand

- Versionen: siehe `CHANGELOG.md`. Version 0.1.0: Seiten, Signal-K-Auswertung, Tastenlogik und Weboberfläche wurden auf einem
  Linux-PC im Simulator gebaut und getestet (`tools/sim`).
- 2026-12-16: Erster ESP32-Bau mit PlatformIO ohne Fehler und Warnungen
  (RAM 20 %, Flash 25 %), per USB-C (COM5) geflasht.
- 2026-12-17: Mit diesem Stand (vor Ton/OTA/neuer Tastenbelegung) auf dem Board vom Nutzer
  bestätigt: Display (Ausrichtung, nicht negativ), Tasten KEY/BOOT, WLAN mit Access-Point-Rückfallebene.
- 2026-12-17: Ton (ES8311), OTA, neue Tastenbelegung und geänderter WLAN-Rückfall aus dem Chat
  übernommen; auf dem Board noch nicht getestet.
- Die Firmware schreibt kaum etwas auf die serielle Schnittstelle; Startmeldungen gehen
  nach einem Reset verloren, weil der USB-CDC-Port erst danach wieder erscheint.

## Umgebung (Windows)

- Shell: PowerShell. `&&` nicht verwenden, Befehle einzeln ausführen.
- PlatformIO ist über die VS-Code-Erweiterung installiert und **nicht** im PATH:
  `$env:USERPROFILE\.platformio\penv\Scripts\pio.exe`
  - Bauen: `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run`
  - Flashen: `... pio.exe run -t upload` (Board per USB-C; COM-Port wird automatisch gefunden)
  - Log: `... pio.exe device monitor` (blockiert; vor einem Upload beenden)
  - Update über WLAN (funktioniert, 2026-12-17): nach dem Bauen
    (falls `rlcd42.local` nicht aufgelöst wird – der Gerätename des Nutzers ist `Obp-lcd`: IP des Geräts, z. B. aus der Systemseite)
    `curl -F "firmware=@.pio/build/rlcd42/firmware.bin" http://rlcd42.local/update`
  - `... pio.exe run -e rlcd42-ota -t upload` scheitert mit „No response from device“: die Windows-Firewall
    blockiert die Rückverbindung des Geräts zum PC. Firewall nicht ohne Rückfrage ändern.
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
| Displaylicht (PWM 1 kHz, nur über MOSFET IRF3708), P1 Pin 13 | 17 |
| Frei auf der Buchsenleiste 2 × 8 | 43 (U0TXD), 44 (U0RXD) |
| Audio: ES8311 (I²C 0x18), I²S MCLK/BCLK/WS/DOUT | 16 / 9 / 45 / 8; Verstärker ein: 46 |
| Taste PWR | keine GPIO, nur Stromversorgung |

ESP32-S3-WROOM-1-N16R8: 16 MB Flash, 8 MB Octal-PSRAM. Display nie mechanisch belasten.

## Aufbau

- `src/main.cpp` – Start, WLAN mit eigenem Access Point als Rückfallebene, Board-Sensoren
- `src/RlcdPanel.*` – ST7305-Treiber (Init-Sequenz nach Waveshare-Beispiel, auf dem Board geprüft)
- `src/Buttons.h` – Tastenabfrage kurz/lang in eigener Task. Bedienung (für den Nutzer heißt KEY „Rechts“,
  BOOT „Links“): Rechts kurz = nächste Seite, lang = Systemseite, Links kurz = nächster Menüpunkt,
  lang = auslösen. Startseite (`bootScreen` in main.cpp) bleibt bis zum ersten Tastendruck
  (`PageManager::holdStartScreen`). Umlaute: Schriften haben Latin-1 0xA0–0xFF auf 0x80–0xDF
  (ä = "\xC4", ö = "\xD6", ü = "\xDC", ° = "\x90"; `dispText()` in main.cpp wandelt UTF-8)
- `src/Anchor.*` – Ankerwache im Hintergrund (lokal und Signal-K-Plugin), Alarmton, Spur, Demo;
  `src/AnchorDraw.*` gemeinsame Zeichnung; Seiten `src/PageAnchorWatch.cpp`, `src/PageAnchorSignalK.cpp`;
  Weboberfläche: /api/anchor (cmd=drop|raise|ack, radius, step; src=sk = an das Plugin).
  Befehle an das Plugin per HTTP POST über `SkClient::post()` (Task, Bearer-Token aus der Konfiguration).
  Quittieren: stumm, bis der Alarm vorbei ist
- `src/SkBrowser.*` + `src/PageSelectValue.cpp` – Seite „SelectValue“: Einzelwert, am Display aus allen
  Werten des Servers gewählt. Eigene Task, REST (`/signalk/v1/api/vessels/self`, Wert jede Sekunde), nicht
  über das Abo in SkClient; höchstens 600 Werte im PSRAM. Auswahl in Preferences „selval“, Schlüssel
  p<Seitennummer>. Offenes Menü: `SelectValue::menuOpen()` lenkt die Tasten in `PageManager::button()` um
- `src/Light.*` + `src/PageLight.cpp` – Displaylicht an GPIO17 (Schaltung: `docs/displaylicht.md`): an/aus, 10 Stufen mit Gamma 2.2, Zustand im
  FRAM-Ersatz (0x10/0x11); Seite „Light“ (Menütasten ON/OFF, -, +), Weboberfläche: /api/light
- `src/Audio.*` – Töne über ES8311 (Registerfolge nach esp_codec_dev), `buzzer()` der Seiten
  läuft über `buzzerHook`
- `src/SkClient.*` – WebSocket zum Signal-K-Server in eigener Task
- `src/SkAuth.*` – Token vom Server (Signal K „device access request“): Anfrage von selbst nach HTTP 401 oder über
  /api/skaccess, Abfrage alle 5 s im Signal-K-Task, laufende Anfrage in Preferences „skauth“; gespeichert wird das
  Token in der Hauptschleife. Token überall über `SkAuth::token()` lesen, nicht aus `cfg.skToken`.
  Der Bordserver heißt `alauna.local` und läuft auf Port 80 (nicht 3000); Lesen ist dort ohne Anmeldung erlaubt
- `src/SkValues.*` – Pfadzuordnung, Delta-Auswertung, Abo-Nachricht (thread-sicher)
- `src/PageManager.*` – Seiten aufbauen, zeichnen, Navigation; `addPageKeys()` ergänzt Tasten auf
  OBP60-Seiten ohne deren Code zu ändern (Windseiten: Taste 6 = MAX, Rücksetzen in `handleKeyCode`); `src/PageSystemSK.cpp` Systemseite
- `src/PagePowerHistory.cpp` + `src/ValueHistory.*` – Seite „PowerHistory“: drei Werte als Verlauf
  über 1 h/4 h/8 h/24 h (je 360 Mittelwerte, nur im RAM, nach Neustart leer); Menütaste 1 = Zeitraum;
  mit „useSimuData“ Demo-Modell (Solar, Verbraucher, SOC) mit 4 h Vorlauf
- `src/Tides.*` + `src/PageTides.cpp` – Seite „Tides“: Abruf in eigener Task. Quellen je Zeile der
  Einstellung „tidePlaces“: `Name; bsh:Kennung` = BSH-Wasserstandsvorhersage (gdi.bsh.de, HTTPS,
  ~110 kB, Stream-Parser mit Filter in den PSRAM, Höhen über SKN, CC BY 4.0: Quelle nennen),
  `Name; Breite; Länge` = Open-Meteo Marine API (HTTP), dazu Signal-K-Plugin signalk-tides für „Boot“;
  Pegelliste für die Weboberfläche: `BSH_GAUGES` in web/index.html (nur Pegel mit HW/NW),
  Extremwerte per Parabel aus Stundenwerten, Kurve als Kosinus zwischen HW/NW, Speicher `/tides.json`;
  gewählter Ort im FRAM-Ersatz 0x12. Startet nur, wenn die Seite in der Seitenliste steht.
  `Name; rws:Kennung` = Rijkswaterstaat (ddapi20-waterwebservices, HTTPS POST OphalenWaarnemingen,
  WATHTE/GETETBRKD2/astronomisch, Höhen über NAP, ohne Windstau); Liste `RWS_GAUGES` in web/index.html
- `src/Weather.*` + `src/PageForecast.cpp` – Seite „Forecast“ (die OBP60-Seite „Weather“ gibt es schon):
  Open-Meteo-Vorhersage (HTTP) für die Orte der Einstellung „weatherPlaces“ und „Boot (GPS)“
  (Position aus `PageManager::position()`, neu laden ab 5 km), stündlich, Speicher `/weather.json`;
  Zeile SA/SU/MA/MU = nächster Auf-/Untergang von Sonne und Mond, berechnet in `src/RiseSet.*`;
  Menütasten ORT und 12/24/48/72 H, FRAM-Ersatz 0x13/0x14
- `src/BoardRtc.*` – Echtzeituhr PCF85063 (I²C 0x51, UTC): stellt beim Start die Systemuhr; bekommt die
  NTP-Zeit bzw. ohne Internet die Signal-K-Zeit (ab 2025); STOP-Bit wird beim Start gelöscht.
  Kopfzeile: Systemuhr vor navigation.datetime (01.01.2022 am Display war die Demo-Zeit des OBP60-Formatierers)
- Offline: Gezeiten `/tides.json`, Wetter `/weather.json`, Karte `/map/z<zoom>.bin` (je Zoomstufe das
  letzte Bild) bleiben gespeichert, bis neue Daten kommen
- `src/MapView.*` + `src/PageMap.cpp` – Seite „Map“: Bild 480 × 340 (1 Bit) vom Maps Converter
  (`get_image_json`, oformat=4, Web-Mercator mit 256-px-Kacheln), Rand 40 px, Neuladen ab 25 px
  Versatz, Task nur solange die Seite gezeigt wird; Einstellungen mapServer/mapType/mapDither,
  Zoom im FRAM-Ersatz 0x15; ohne GPS Demo-Position `Anchor::demoPosition()` (Juist 53.6697/6.9989)
  Kartenpfeil: Länge = SOG × 600 s (Weg in 10 min), Richtung COG, sonst HDT; mit Demo nicht prüfbar (kein SOG)
- `src/PageAnchorMap.cpp` – Seite „AnchorMap“: lokale Ankerwache auf der Karte (MapView), Zoom aus Radius/Maximum;
  Alarmsprung in PageManager::loop fällt auf AnchorMap zurück, wenn es keine Seite AnchorWatch gibt
- Fluid-Seite: `PageManager::fluidTitle()` überschreibt „Fluid“ mit dem Tankinhalt (Option page<n>fluid)
- `src/NoGoZone.*` – toter Bereich auf den Windseiten, vom PageManager nach der OBP60-Seite gezeichnet
  (Einstellung noGoAngle; Seite Wind: Modus/Größe aus FRAM_WIND_MODE/FRAM_WIND_SIZE, Lupe = 3·Winkel−30)
- WLAN: `src/wifi_secrets.h` (in .gitignore, Vorlage `wifi_secrets.example.h`) mit dem Bord-WLAN;
  `beginSta()` in main.cpp wechselt alle 20 s zwischen eingestelltem und eingebautem WLAN.
  Sicherheitsmodus nach 3 Abstürzen (RTC-Zähler, `checkCrashes()`)
- `src/AppConfig.*` – Konfiguration als JSON (`/config.json` auf LittleFS)
- `src/WebUI.*` – Webserver; Oberfläche in `web/index.html`
- `lib/obp60/` – OBP60-Seiten und Hilfsfunktionen; Herkunft in `lib/obp60/UPSTREAM.md`

## Regeln

- **Die unverändert übernommenen OBP60-Dateien nicht ändern** (alle `Page*.cpp` außer
  `PageSkyView.cpp`, `OBP60Formatter.cpp`, `OBPcharts.*`, `OBPDataOperations.*`,
  `OBPRingBuffer.tpp`, `movingAvg.*`, `Graphics.*`, `fonts/`, `images/`).
  Kompilierfehler dort über die Ersatz-Header lösen (`GwApi.h`, `OBP60Extensions.h`,
  `GwSynchronized.h` usw.) oder in `src/`. Jede Änderung an `lib/obp60` in `UPSTREAM.md` vermerken.
- Versionierung (SemVer): neue Seite/Funktion = MINOR, Fehlerbehebung = PATCH. Bei jeder Version
  `FW_VERSION` in `src/AppConfig.h` erhöhen, Eintrag in `CHANGELOG.md`, Commit mit Tag `vX.Y.Z`,
  `git push --follow-tags`. Zwischenstände ohne neue Nummer nur bei unfertiger Arbeit.
- Nach Änderungen an `web/index.html`: `python tools/embed_html.py` ausführen
  (erzeugt `src/web_index.h`). Python: `$env:USERPROFILE\.platformio\penv\Scripts\python.exe`
- Nach jedem erfolgreichen Schritt mit aussagekräftiger Nachricht committen und gleich nach GitHub
  pushen (`git push`; Remote `origin` = öffentliches Repo bickes-cgn/rlcd42-OBP-SignalK-Display, Zweig master).
- Dateien, die an den Nutzer gehen (Zip usw.), mit Datum/Uhrzeit im Namen:
  `name-YYYY-MM-DD-HHMM.ext`.
- Das Boot hat einen Aluminiumrumpf: keine Vorschläge, die eine leitende Verbindung zwischen
  Gerät und Rumpf oder eine zweite Masseverbindung zum Bordnetz herstellen.

## Offene Punkte

1. Display: auf dem Board geprüft (2026-12-17). Referenz bei späteren Problemen:
   https://github.com/waveshareteam/ESP32-S3-RLCD-4.2, `examples/arduino/examples/07_Audio_Test/display_bsp.cpp`.
2. Ton: ES8311 auf dem Board geprüft (2026-12-17): Ankeralarm und Tastentöne hörbar. Kurze Töne brauchen
   die Anlaufzeit des Verstärkers (`AMP_STARTUP_MS` in `src/Audio.cpp`, 150 ms; 10 ms waren zu kurz, mit 80 ms fehlten
   einzelne Töne) und `AMP_HOLD_MS` (30 s Nachlauf).
3. Neue Tastenbelegung, neuer WLAN-Rückfall (Systemseite automatisch, Pause bei Handy im AP),
   OTA-Update und Signal-K-Verbindung (Systemseite: KEY lang) auf dem Board prüfen.
4. Seite PowerHistory: Darstellung mit Demowerten auf dem Board geprüft (2026-12-17);
   mit echten Signal-K-Werten noch prüfen.
5. Displaylicht: Software fertig und auf dem Board geprüft, LED-Filament mit IRF3708 (`docs/displaylicht.md`)
   noch nicht angeschlossen. Geplant: externe Taster auf GPIO44/43 für das
   wasserdichte Gehäuse.
6. Ankerwache: ein gesetzter Anker bleibt über einen Neustart erhalten (in 0.12.0 kurz geändert, in
   0.13.0 auf Wunsch des Nutzers zurück: Stromausfall vor Anker darf die Wache nicht abschalten).
   Ankerseiten mit echtem GPS und dem Signal-K-Plugin „Anchor Alarm“ prüfen (bisher nur Demowerte),
   auch die Befehle DROP/RAISE/Radius an das Plugin (Schreibrecht, Antwort des Servers).
7. Gezeiten: BSH (Helgoland, Cuxhaven) und Open-Meteo auf dem Board geprüft (2026-12-17); Open-Meteo
   ist in Flussmündungen und Häfen ungenau. PEGELONLINE hat keine Vorhersagen (nur Messwerte).
   „Boot (Signal K)“ mit dem Plugin signalk-tides noch nicht geprüft. Ostsee-Pegel des BSH haben
   keine HW/NW und sind nicht in der Liste. Rijkswaterstaat (Vlissingen) auf dem Board geprüft (2026-12-17).
9. 2026-12-19: Nach dem Anhängen der Seite Map per /api/config war das Gerät nicht mehr im WLAN
   und die Konfiguration stand danach auf Grundeinstellung (Gerätename „rlcd42“, 8 Seiten).
   Ursache ungeklärt. Per USB 0.11.0 aufgespielt, Konfiguration vom 17.12. zurückgespielt.
   Map und toter Bereich auf dem Board geprüft. Bei Änderungen an der Seitenliste darauf achten.
8. Wetterseite Forecast mit Open-Meteo auf dem Board geprüft (2026-12-17); „Boot (GPS)“ mit echter
   Position noch prüfen.
10. 2026-12-26: Direkt nach dem OTA-Update auf 0.17.0 war das Gerät rund 2 Minuten nicht im WLAN, danach wieder da,
    ohne Absturz (Laufzeit zählte durch), Konfiguration unverändert. Ursache ungeklärt, beobachten.
11. 2026-12-28: Zugriffsanfrage (SkAuth) auf dem Board gegen einen nachgebauten Server geprüft (von selbst, Knopf,
    Genehmigung, Neustart, ungültiges Token, Ablehnung, gesperrt, ohne Zugriffsschutz); Genehmigung am echten Bordserver
    noch nicht. Verbindung zum Bordserver steht. WLAN-Aussetzer aus Punkt 10 wieder aufgetreten: ab 13:25 Uhr rund
    5½ Minuten weg ohne Neustart (Laufzeit zählte durch), davor zweimal mehrere Minuten, auch mit 0.17.0.
    Verdacht (nicht belegt): Wechsel zum eingebauten WLAN alle 20 s oder Suchpause, solange ein Handy im eigenen AP ist.
