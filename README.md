# RLCD42 Signal K – Bordanzeige für das Waveshare ESP32-S3-RLCD-4.2

Firmware, die Signal-K-Werte über WLAN auf einem 4,2"-Reflektiv-LCD (400 × 300, ST7305) anzeigt.
Die Seitenlayouts stammen aus dem OBP60-V2-Projekt (Open Boat Projects, `esp32-nmea2000-obp60`);
das OBP60 hat dieselbe Auflösung, die Seiten passen deshalb pixelgenau. Statt NMEA2000/NMEA0183
liefert ein Signal-K-Server (z. B. OpenPlotter) die Daten. Dazu kommen eigene Seiten für Gezeiten,
Wetter, Karte, Ankerwache, Energieverlauf und frei wählbare Einzelwerte.

![Eigene Seiten](docs/eigene-seiten.png)

*Aufnahmen vom Gerät (Version 0.17.0) mit Demowerten; Gezeiten und Wetter sind echt.*

Alle Änderungen je Version stehen in [CHANGELOG.md](CHANGELOG.md).

> **Kein Navigationsgerät.** Karte, Gezeiten, Wetter und Ankeralarm sind Hilfen. Sie ersetzen weder
> amtliche Unterlagen noch die Ankerwache.

## OBP40

Ausführliche Anleitung: [docs/OBP40.md](docs/OBP40.md).

**So sieht es aus** – lasst euch von meinem alten Display nicht abschrecken:

<img src="docs/obp40-karte.png" width="500" alt="Vollbildkarte mit AIS auf dem OBP40">

*Bildschirmbild vom Gerät. Karte © OpenStreetMap-Mitwirkende, OpenSeaMap.*

Zweites Build-Ziel `obp40` für das OBP40 V1 (Elecrow CrowPanel 4.2: ESP32-S3-N8R8, E-Paper GDEY042T81).
Auf dem Gerät gelaufen (2026-12-29, Update über WLAN): Start, WLAN, Signal K, Kartenseite. Tasten, Ton und Rückweg noch nicht geprüft.

```
pio run -e obp40 -t upload   # über USB (CH340-Wandler)
```

| Taste | Funktion |
| --- | --- |
| Drehrad vor / zurück | nächste / vorige Seite, in der Werteliste: Zeile |
| Drehrad drücken | gewählten Menüpunkt auslösen |
| MENU kurz / lang | nächsten Menüpunkt wählen / Systemseite |
| EXIT | Auswahl aufheben, in der Werteliste: eine Ebene zurück |

**Ohne Kabel** von der OBP60/OBP40-Originalfirmware: deren Weboberfläche → Update →
`.pio/build/obp40/firmware.bin`. Die Warnung „different type: obp40_signalk“ ist dabei normal.

**Log:** `http://obp40.local/log` (Gerätename ggf. anpassen) zeigt die Meldungen, auch die von vor einem
Neustart oder Absturz; beim Ausschalten gehen sie verloren.

**Zurück zur vorherigen Firmware:** EXIT gedrückt halten und einschalten bzw. neu starten (2 s halten).

Einstellung „Nach dem Start weißes Bild“: statt der Startseite bleibt das Display bis zum ersten Tastendruck weiß.

**AIS auf der Kartenseite:** fahrende Schiffe aus Signal K (ab ca. 1 kn, Position höchstens 5 min alt) als
Dreieck in Kursrichtung mit Weg der nächsten 2 Minuten und Namen ab Zoom 13. Menüpunkt `AIS` schaltet um: aus, ein (nur fahrende),
alle (auch liegende als hohle Raute, Name ab Zoom 15).
In der unteren Zeile wechseln alle 4 s die Daten des nächsten fahrenden Schiffs (Name, von/bis,
Maße und Tiefgang, Nationalität, Entfernung mit Fahrt und Kurs) und der Kartenvermerk (1 s). AIS sendet
nur ein Ziel; „von“ erscheint nur, wenn an Bord „A-B“ eingegeben ist.
Fährt kein Schiff, stehen unten grau die Namen der letzten drei, die gefahren sind.
Fahrende Schiffe ziehen eine Spur aus Ringen der letzten 30 Minuten. Die AIS-Daten werden dafür
auch im Hintergrund gesammelt (alle 20 s); nach einem Neustart füllt sich die Spur neu.
Anzeige mit Verzögerung, keine Kollisionswarnung.

**Kopfzeile und Tastenbeschriftung ausblenden:** Einstellung `keyHide` (Sekunden, 0 = nie). Nach dieser Zeit ohne
Tastendruck verschwinden Kopf- und Fußzeile bis zum nächsten Druck; die Taste wirkt dabei wie gewohnt.
Die Karte füllt dann den ganzen Bildschirm.

Gerätename `obp40` (`http://obp40.local`), eigenes WLAN **obp40**, Passwort **rlcd4242**.
Das Display wird nur bei geändertem Bild aufgefrischt; gegen Schattenbilder voll nach einem Seitenwechsel
und spätestens alle 3 Minuten bzw. 120 Teilauffrischungen. Displaylicht entfällt.

## Stand

Auf dem Board geprüft: Display, Tasten, Ton, WLAN, Update über WLAN, Weboberfläche und die eigenen Seiten,
größtenteils mit Demowerten; Gezeiten- und Wetterdaten waren echt.

Noch offen:

- Betrieb mit echten Bordwerten: Ankerseiten mit GPS, Plugin „Anchor Alarm“, PowerHistory,
  Kartenpfeil mit Fahrt, Gezeiten über das Plugin signalk-tides
- LED-Filament als Displaylicht: Firmware und Schaltplan fertig, noch nicht aufgebaut

## Eigene Seiten

| Seite | Inhalt |
| --- | --- |
| **SelectValue** | ein großer Einzelwert, am Display aus allen Werten des Signal-K-Servers gewählt |
| **PowerHistory** | drei Werte (Vorgabe: Ladezustand, Batteriestrom, Solarspannung) als Verlauf über 1/4/8/24 h |
| **Tides** | Gezeitenkurve über 24 h mit Meterskala, Wasserstand jetzt, nächste vier HW/NW |
| **Forecast** | Wind und Böen (Beaufort-Skala), Windrichtung, Luftdruck und Regen über 12/24/48/72 h, Vorhersage für die Hälfte und das Ende des Zeitraums, nächster Auf- und Untergang von Sonne (SA, SU) und Mond (MA, MU) |
| **Map** | Seekarte mit eigener Position; der Pfeil zeigt, wo das Boot in 10 Minuten ist |
| **AnchorWatch** | Ankerwache, die das Gerät selbst rechnet, mit Alarmton |
| **AnchorMap** | dieselbe Ankerwache auf der Seekarte |
| **AnchorSignalK** | Anzeige und Bedienung des Signal-K-Plugins „Anchor Alarm“ |
| **Light** | Displaylicht schalten und dimmen |

Ergänzt an OBP60-Seiten: toter Bereich gegen den Wind auf Wind, WindRose und WindRoseFlex (Winkel einstellbar),
Maximalwind mit Rücksetzen auf den Windseiten, Tankinhalt auf der Fluid-Seite.

**Ankerwache:** Der Alarm läuft auch, wenn eine andere Seite gezeigt wird, und das Display springt dann auf die
Ankerseite. Jede Taste schaltet den Ton ab, bis der Alarm vorbei ist. Ein gesetzter Anker bleibt über einen
Neustart erhalten, damit ein Stromausfall die Wache nicht abschaltet.

## Übernommene OBP60-Seiten

OneValue, TwoValues, ThreeValues, FourValues, FourValues2, SixValues, Wind, WindPlot, WindRose,
WindRoseFlex, Compass, Autopilot, XTETrack, Current, DST810, RudderPosition, KeelPosition, RollPitch,
Clock, Weather, BME280, Voltage, Battery, Battery2, Solar, Generator, Fluid, SkyView, WhitePage.
Bilder: [docs/seiten.png](docs/seiten.png) (Simulator, Stand 0.1.0).

Die Quellen liegen in `lib/obp60`; Herkunft und die wenigen Änderungen stehen in
[lib/obp60/UPSTREAM.md](lib/obp60/UPSTREAM.md). Eine neue OBP60-Seite lässt sich nachziehen: Datei nach
`lib/obp60` kopieren und in `src/PageManager.cpp` in die Liste eintragen.

Nicht übernommen: Navigation (dafür **Map**), Alarm, DigitalOut und System (dafür eine eigene Systemseite).
Die Autopilot-Seite zeigt nur an, ihre Tasten sind auch im OBP60-Quelltext ohne Funktion.

## Bauen und Flashen

Voraussetzung: [PlatformIO](https://platformio.org) (VS Code oder Kommandozeile).

Optional das Bord-WLAN fest einbauen: `src/wifi_secrets.example.h` nach `src/wifi_secrets.h` kopieren und
ausfüllen. Die Datei wird nicht ins Repo übernommen. Ohne sie wird das WLAN später im Browser eingetragen.
Eine Firmware mit eingebautem WLAN enthält das Passwort und sollte nicht weitergegeben werden.

```
pio run                 # bauen
pio run -t upload       # über USB-C flashen
pio device monitor      # Log ansehen
```

Klappt der Upload nicht: BOOT gedrückt halten, mit PWR neu einschalten, BOOT loslassen.

Der erste Upload muss per USB erfolgen, spätere Updates gehen über WLAN:

- **Weboberfläche:** System → Firmware-Update, Datei `.pio/build/rlcd42/firmware.bin`
- **Kommandozeile:** `curl -F "firmware=@.pio/build/rlcd42/firmware.bin" http://rlcd42.local/update`
- **PlatformIO:** `pio run -e rlcd42-ota -t upload`. Das braucht eine Verbindung vom Gerät zurück zum PC,
  die die Windows-Firewall blockieren kann.

Wurde der Gerätename geändert, `rlcd42.local` anpassen oder die IP-Adresse von der Systemseite verwenden.

## Erste Schritte

1. Nach dem ersten Start erklärt die Startseite die Tasten. Eine beliebige Taste führt weiter.
2. Ohne eingebautes WLAN öffnet das Gerät ein eigenes WLAN **rlcd42** (Passwort **rlcd4242**).
   Die Systemseite zeigt die Zugangsdaten.
3. Im Browser `http://192.168.4.1` öffnen → **Netzwerk**: Bord-WLAN und Passwort eintragen.
   Die Adresse des Signal-K-Servers kann leer bleiben (Suche per mDNS) – schneller und
   zuverlässiger ist die feste IP, z. B. `10.10.10.1`, Port `3000`.
4. **Speichern & Neustart**. Danach ist das Gerät im Bordnetz unter `http://rlcd42.local` erreichbar.

Verlangt der Signal-K-Server eine Anmeldung, fragt das Display von selbst um Zugriff an. In der Verwaltung des
Servers unter **Security → Access Requests** die Anfrage „RLCD42 Display“ genehmigen (Ablauf `NEVER`); das Token
holt und speichert das Display dann allein. Zum Anzeigen reicht *Read*, für Befehle an das Plugin „Anchor Alarm“
ist bei Zugriffsschutz *Read/Write* nötig. Erlaubt der Server das Lesen ohne Anmeldung, kommt keine Anfrage von
selbst: dann unter **Netzwerk** auf **Zugriff anfordern** drücken.

Steht das Bild auf dem Kopf: Einstellungen → „Display um 180° drehen“.

### Wenn das Bord-WLAN nicht erreichbar ist

Findet das Display kein bekanntes WLAN, öffnet es sein eigenes WLAN **rlcd42**
(Passwort wie oben) – 15 s nach dem Start bzw. 30 s nach einem Verbindungsverlust – und zeigt
die Systemseite mit Name, Passwort und Adresse `http://192.168.4.1`. Dort lassen sich alle
Einstellungen ändern.

- Solange ein Handy mit dem eigenen WLAN verbunden ist, pausiert die Suche nach dem Bord-WLAN
  (sonst wechselt der Funk den Kanal und das Handy fliegt raus). 10 s nach dem Trennen sucht
  das Display weiter.
- Kommt das Bord-WLAN zurück, springt das Display von der Systemseite zurück zu den Seiten.
  Das eigene WLAN schließt sich 60 s nach der letzten Nutzung.

Nach drei Abstürzen hintereinander startet das Gerät im Sicherheitsmodus ohne Karte, Gezeiten und Wetter,
damit es erreichbar bleibt.

## Bedienung mit den zwei Tasten

| Taste | kurz | lang (0,7 s) |
|-------|------|--------------|
| **Rechts** (KEY) | nächste Seite, nach der letzten wieder die erste | Systemseite ein/aus |
| **Links** (BOOT) | nächsten Menüpunkt wählen | gewählten Menüpunkt auslösen |

Die Menüpunkte stehen in der Fußzeile (z. B. `MODE`, `ORT`, `ZOOM +`), der gewählte erscheint invers. Nach dem
letzten Punkt hebt Links die Auswahl auf, ebenso 10 s ohne Tastendruck. Die mittlere Taste **PWR** gehört
zur Stromversorgung (Einschalten, lang = Ausschalten) und ist für die Firmware nicht lesbar.

Die zuletzt gezeigte Seite und die Modi der Seiten bleiben über einen Neustart erhalten.

### Einzelwert auswählen (Seite SelectValue)

Die Menütaste `WERT` öffnet eine Liste aller Werte, die der Signal-K-Server gerade kennt, als Baum
(`electrical` → `batteries.house` → `voltage`). Solange die Liste offen ist, gilt:

| Taste | kurz | lang |
|-------|------|------|
| **Links** | nächste Zeile | Gruppe öffnen / Wert übernehmen |
| **Rechts** | eine Ebene zurück, ganz oben: Liste schließen | Systemseite |

Die Seite kann mehrfach in der Seitenliste stehen, jede merkt sich ihren Wert (nach ihrer Position in der Liste).

## Daten aus dem Internet

Gezeiten, Wetter und Karte brauchen Internet über das Bord-WLAN. Die zuletzt geladenen Daten bleiben auf dem
Gerät gespeichert und werden offline weiter angezeigt.

| Daten | Quelle | Hinweis |
| --- | --- | --- |
| Gezeiten Deutschland | BSH-Wasserstandsvorhersage (CC BY 4.0) | amtlich, mit Windstau, über Seekartennull |
| Gezeiten Niederlande | Rijkswaterstaat | astronomisch ohne Windstau, über NAP |
| Gezeiten anderswo | Open-Meteo Marine | Rechenmodell, in Häfen und Flussmündungen ungenau |
| Gezeiten am Boot | Signal-K-Plugin signalk-tides | kein eigener Abruf, noch nicht geprüft |
| Wetter | Open-Meteo | stündlich, auch für die GPS-Position |
| Karte | Maps Converter der Open Boat Projects | OpenStreetMap + OpenSeaMap und weitere |

Auf- und Untergang von Sonne und Mond berechnet das Gerät selbst. Die Uhrzeit kommt aus dem Internet (NTP), sonst von
Signal K; die Echtzeituhr des Boards hält sie über einen Neustart.
Die Zeitzone ist ein fester Wert in den Einstellungen und muss für die Sommerzeit umgestellt werden.

## Ton

Ein Lautsprecher an der MX1.25-Buchse des Boards gibt Tastentöne und den Ankeralarm über den Codec ES8311 aus.
Lautstärke und Tastenton unter Einstellungen, Testton unter System. Lautstärke 0 schaltet den Ton
ganz ab, **auch den Ankeralarm**.

## Displaylicht

LED-Filament über einen MOSFET IRF3708 an GPIO17, zehn Helligkeitsstufen: Schaltplan und Prüfschritte in
[docs/displaylicht.md](docs/displaylicht.md). Bedienung auf der Seite **Light** oder in der Weboberfläche.

## Weboberfläche

- **Seiten:** Seiten hinzufügen, löschen, umsortieren, Typ wählen und die freien Werte belegen.
  Oben ein Live-Bild des Displays mit den Tasten zum Fernbedienen. Bis zu 30 Seiten.
- **Werte:** Zuordnung Kurzname → Signal-K-Pfad, Format und Faktor. Eigene Werte anlegen.
  „Pfade vom Signal-K-Server laden“ holt die vorhandenen Pfade als Vorschlagsliste.
- **Einstellungen:** Einheiten, Zeitzone, Darstellung, Orte für Gezeiten und Wetter, Karte, Ton,
  toter Bereich, Pfade für Batterie-/Solar-/Wetterseiten, Simulationsdaten.
- **System:** Status, Konfiguration exportieren/importieren, Firmware-Update, Werkseinstellungen.

Änderungen werden mit **Speichern & Neustart** übernommen (die Seiten werden beim Start aufgebaut).
Die Konfiguration liegt als `/config.json` im Flash. Vor größeren Änderungen exportieren. WLAN-Passwort und
Token stehen nicht im Export.

„Simulationsdaten anzeigen“ füllt die Seiten mit Demowerten. An Bord ausschalten.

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

## Aufbau

```
src/main.cpp            Start, WLAN, Sensoren des Boards
src/RlcdPanel.*         ST7305-Treiber
src/Buttons.h           Tastenabfrage (kurz/lang)
src/BoardRtc.*          Echtzeituhr des Boards
src/Audio.*, Light.*    Ton und Displaylicht
src/SkClient.*          WebSocket zum Signal-K-Server (eigene Task)
src/SkAuth.*            Zugriffsanfrage und Token für den Signal-K-Server
src/SkValues.*          Pfadzuordnung, Delta-Auswertung, Abo-Nachricht
src/SkBrowser.*         Liste aller Server-Werte für SelectValue
src/PageManager.*       Seiten aufbauen, zeichnen, Navigation
src/Page*.cpp           eigene Seiten
src/Tides.*, Weather.*  Gezeiten und Wetter laden und speichern
src/RiseSet.*           Auf- und Untergang von Sonne und Mond
src/MapView.*           Karte
src/Anchor*             Ankerwache
src/NoGoZone.*          toter Bereich auf den Windseiten
src/AppConfig.*         Konfiguration (JSON)
src/WebUI.*             Webserver;  web/index.html → src/web_index.h (tools/embed_html.py)
lib/obp60/              OBP60-Seiten und Hilfsfunktionen, GwApi.h als Ersatz der Gateway-Schnittstelle
tools/sim/              PC-Simulator und Tests (Linux)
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
