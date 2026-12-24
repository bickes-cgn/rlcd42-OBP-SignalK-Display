# RLCD42 Signal K – Anzeige für das Waveshare ESP32-S3-RLCD-4.2

Firmware, die Signal-K-Werte über WLAN auf dem 4,2"-Reflektiv-LCD (400 × 300, ST7305) anzeigt.
Die Seitenlayouts stammen aus dem OBP60-V2-Projekt (Open Boat Projects, `esp32-nmea2000-obp60`);
das OBP60 hat dieselbe Auflösung, die Seiten laufen deshalb pixelgenau. Statt NMEA2000/NMEA0183
liefert ein Signal-K-Server (z. B. OpenPlotter) die Daten.

**Stand 0.1.0:** Die Seiten, die Signal-K-Auswertung, die Tastenlogik und die Web-Schnittstelle sind
auf dem PC im Simulator gebaut und geprüft (`tools/sim`). Für den ESP32 kompiliert und auf dem Board
ausprobiert ist die Firmware noch **nicht** – der erste Bau mit PlatformIO und der erste Start auf der
Hardware stehen aus (siehe „Erster Start – was zu prüfen ist“).

## Bauen und Flashen

Voraussetzung: [PlatformIO](https://platformio.org) (VS Code oder Kommandozeile).

```
pio run                 # bauen
pio run -t upload       # über USB-C flashen
pio device monitor      # Log ansehen
```

Falls das Board nicht in den Download-Modus geht: BOOT gedrückt halten, USB anstecken, loslassen.
Spätere Updates gehen ohne Kabel:

- **aus PlatformIO:** `pio run -e rlcd42-ota -t upload` – sendet an `rlcd42.local` mit dem
  Passwort des eigenen WLANs (`rlcd4242`). Wurden Gerätename oder Passwort geändert, in
  `platformio.ini` unter `[env:rlcd42-ota]` anpassen; statt des Namens geht auch die IP.
- **über die Weboberfläche:** System → Firmware-Update, Datei `.pio/build/rlcd42/firmware.bin`.

Der erste Upload muss per USB erfolgen.

## Erste Schritte

1. Nach dem ersten Start öffnet das Gerät ein eigenes WLAN **rlcd42** (Passwort **rlcd4242**).
   Die Systemseite auf dem Display zeigt die Zugangsdaten.
2. Im Browser `http://192.168.4.1` öffnen → **Netzwerk**: Bord-WLAN und Passwort eintragen.
   Die Adresse des Signal-K-Servers kann leer bleiben (Suche per mDNS) – schneller und
   zuverlässiger ist die feste IP, z. B. `10.10.10.1`, Port `3000`.
3. **Speichern & Neustart**. Danach ist das Gerät im Bordnetz unter `http://rlcd42.local` erreichbar.

Der Signal-K-Server muss lesenden Zugriff ohne Anmeldung erlauben (Standard) – sonst unter
Netzwerk ein Token eintragen.

### Wenn das Bord-WLAN nicht erreichbar ist

Findet das Display das eingestellte WLAN nicht, öffnet es sein eigenes WLAN **rlcd42**
(Passwort wie oben) – 15 s nach dem Start bzw. 30 s nach einem Verbindungsverlust – und zeigt
die Systemseite mit Name, Passwort und Adresse `http://192.168.4.1`. Dort lassen sich alle
Einstellungen ändern.

- Solange ein Handy mit dem eigenen WLAN verbunden ist, pausiert die Suche nach dem Bord-WLAN
  (sonst wechselt der Funk den Kanal und das Handy fliegt raus). 10 s nach dem Trennen sucht
  das Display weiter.
- Kommt das Bord-WLAN zurück, springt das Display von der Systemseite zurück zu den Seiten.
  Das eigene WLAN schließt sich 60 s nach der letzten Nutzung.

## Bedienung mit den zwei Tasten

Jede Taste hat eine Aufgabe: **KEY** blättert durch die Seiten, **BOOT** durch die Menüpunkte
der Seite.

| Taste | kurz | lang (0,7 s) |
|-------|------|--------------|
| **KEY**  | nächste Seite (nach der letzten wieder die erste) | Systemseite ein/aus |
| **BOOT** | nächsten Menüpunkt wählen | gewählten Menüpunkt auslösen |

Die Menüpunkte sind die Funktionstasten des OBP60 in der Fußzeile (z. B. `MODE`, `SRC`, `ZOOM`).
Der gewählte Punkt erscheint invers. Nach dem letzten Punkt hebt BOOT die Auswahl auf, ebenso
10 s ohne Tastendruck. Die mittlere Taste **PWR** gehört zur Stromversorgung des Boards
(Einschalten, lang = Ausschalten) und ist für die Firmware nicht lesbar.

Die zuletzt gezeigte Seite und die Modi der Seiten bleiben über einen Neustart erhalten.

## Einzelwert am Display auswählen (Seite SelectValue)

Die Menütaste `WERT` öffnet eine Liste aller Werte, die der Signal-K-Server gerade kennt, als Baum
(`electrical` → `batteries.house` → `voltage`). In der Liste:

| Taste | kurz | lang |
|-------|------|------|
| **BOOT** (links) | nächste Zeile | Gruppe öffnen / Wert übernehmen |
| **KEY** (rechts) | eine Ebene zurück, ganz oben: Liste schließen | Systemseite |

Der gewählte Wert bleibt über einen Neustart erhalten. Die Seite kann mehrfach in der Seitenliste
stehen, jede merkt sich ihren Wert (nach ihrer Position in der Liste).

## Displaylicht

LED-Filament über einen MOSFET IRF3708 an GPIO17: Schaltplan und Prüfschritte in
[docs/displaylicht.md](docs/displaylicht.md). Bedienung auf der Seite **Light** oder in der Weboberfläche.

## Töne

Ein Lautsprecher an der MX1.25-Buchse des Boards (liegt bei) gibt Töne über den Codec ES8311 aus:
Tastenton (BOOT lang: höherer Ton, ohne gewählten Menüpunkt: tiefer Ton), Weckton der
Uhr-Seite und künftige Alarme. Lautstärke und Tastenton unter Einstellungen, Testton unter System.
Lautstärke 0 schaltet den Ton ganz ab.

## Seiten bearbeiten (Weboberfläche)

- **Seiten:** Seiten hinzufügen, löschen, umsortieren, Typ wählen und die freien Werte belegen.
  Oben ein Live-Bild des Displays mit den Tasten zum Fernbedienen. Bis zu 30 Seiten.
- **Werte:** Zuordnung Kurzname → Signal-K-Pfad, Format und Faktor. Eigene Werte anlegen.
  „Pfade vom Signal-K-Server laden“ holt die vorhandenen Pfade als Vorschlagsliste.
- **Einstellungen:** Einheiten, Zeitzone, Darstellung, Pfade für Batterie-/Solar-/Wetterseiten.
- **System:** Status, Konfiguration exportieren/importieren, Firmware-Update, Werkseinstellungen.

Änderungen werden mit **Speichern & Neustart** übernommen (die Seiten werden beim Start aufgebaut).
Die Konfiguration liegt als `/config.json` im Flash.

### Werte und Pfade

Signal K rechnet durchgehend in SI-Einheiten (rad, m/s, m, K, Pa) – genau das erwartet der
OBP60-Formatierer. Die Umrechnung in kn, °, °C … macht das Gerät nach den Einstellungen.

- `a|b` – Alternativen, der erste Pfad mit Daten gewinnt
- `pfad#teil` – Teilwert eines Objekts: `navigation.position#latitude`, `navigation.attitude#roll`
- `#date` / `#time` – Datum bzw. Uhrzeit aus `navigation.datetime`
- **Faktor:** z. B. 100 für Verhältnis → Prozent, 60 für Hz → 1/min
- Namen mit Präfix **xdr** (wie beim OBP60) werden ohne Präfix angezeigt und können als
  Verlaufsdiagramm dargestellt werden (OneValue/TwoValues/Weather → Taste `MODE`)
- Ein Signal-K-Pfad kann auch direkt als Wertname in eine Seite eingetragen werden (Import/JSON)

Vorbelegt sind u. a. SOG, COG, STW, HDT, HDM, AWA, AWS, TWA, TWS, TWD, DBT, DBS, WTemp, Log, LAT,
LON, GPST, GPSD, HDOP, RPOS, ROT, DTW, BTW, XTE, SET, DFT sowie xdrRoll, xdrPitch, xdrBaro,
xdrAirTemp, xdrHumid, xdrRPM (`propulsion.main.revolutions`), xdrBatV, xdrBatA, xdrFuel, xdrWater.
Die Batterie-Pfade (`electrical.batteries.house.*`) sind eine Annahme und müssen ggf. an die
Kennung im eigenen Server angepasst werden. Fehlt der wahre Wind im Server, wird er aus
scheinbarem Wind, Fahrt und Kurs berechnet (abschaltbar).

## Übernommene Seiten

OneValue, TwoValues, ThreeValues, FourValues, FourValues2, SixValues, Wind, WindPlot, WindRose,
WindRoseFlex, Compass, Autopilot, XTETrack, Current, DST810, RudderPosition, KeelPosition, RollPitch,
Clock, Weather, BME280, Voltage, Battery, Battery2, Solar, Generator, Fluid, SkyView, WhitePage.

Die Seitenquellen liegen unverändert in `lib/obp60` (Stand upstream: siehe `lib/obp60/UPSTREAM.md`);
neue OBP60-Seiten lassen sich so nachziehen: Datei nach `lib/obp60` kopieren und in
`src/PageManager.cpp` in die Liste eintragen.

Noch nicht dabei:

- **Navigation** (Kartenseite) – lädt Kartenkacheln von einem eigenen Kartenserver
- **DigitalOut** – schaltet die OBP60-Ausgänge (PCF8574), die es hier nicht gibt
- **Alarm** und die Alarmfunktionen des OBP60
- **System** des OBP60 – ersetzt durch eine eigene Systemseite (BOOT lang)
- Summer, LEDs und Hintergrundbeleuchtung des OBP60 gibt es am Board nicht
- Die Autopilot-Seite zeigt nur an: die Tasten `-10 / -1 / Auto / +1 / +10` sind auch im
  OBP60-Quelltext noch ohne Funktion

## Erster Start – was zu prüfen ist

Diese Teile konnten nur gegen Platzhalter der ESP32-Bibliotheken geprüft werden:

1. **Bauen:** `pio run` – Fehlermeldungen des ersten Baus bitte zurückmelden.
2. **Display:** Initialisierung und Pixelzuordnung folgen dem Referenztreiber von Waveshare
   (`src/RlcdPanel.cpp`). Steht das Bild auf dem Kopf: Einstellungen → „Display um 180° drehen“.
   Ist es negativ: Einstellungen → Darstellung „Inverse“.
3. **Tasten:** KEY = GPIO18, BOOT = GPIO0 (`src/Board.h`).
4. **WLAN / Signal K:** Systemseite (BOOT lang) zeigt IP, Server und Zustand der Verbindung.

## Aufbau

```
src/main.cpp          Start, WLAN, Sensoren des Boards
src/RlcdPanel.*       ST7305-Treiber
src/Buttons.h         Tastenabfrage (kurz/lang)
src/SkClient.*        WebSocket zum Signal-K-Server (eigene Task)
src/SkValues.*        Pfadzuordnung, Delta-Auswertung, Abo-Nachricht
src/PageManager.*     Seiten aufbauen, zeichnen, Navigation
src/PageSystemSK.cpp  Systemseite
src/AppConfig.*       Konfiguration (JSON)
src/WebUI.*           Webserver;  web/index.html → src/web_index.h (tools/embed_html.py)
lib/obp60/            OBP60-Seiten und Hilfsfunktionen, GwApi.h als Ersatz der Gateway-Schnittstelle
tools/sim/            PC-Simulator und Tests
```

### Simulator

```
cd tools/sim
./get_deps.sh                      # einmalig: Bibliotheken holen
./build.sh && mkdir -p out && ./build/sim out all_pages.json   # alle Seiten als PBM-Bilder
python3 sheet.py out uebersicht.png 3                          # Übersicht (braucht Pillow)
./hwtest.sh                        # main.cpp, Webserver, Treiber gegen ESP32-Platzhalter
node webtest.js                    # Weboberfläche (braucht jsdom, nach hwtest.sh)
```

## Lizenz

GPL-2.0 (wie das OBP60-Projekt, aus dem die Seiten stammen). Seitenlayouts, Formatierer, Diagramme
und Schriften: © Open Boat Projects / Norbert Walter und Mitwirkende,
https://github.com/norbert-walter/esp32-nmea2000-obp60
