# Änderungen

Versionsnummern nach [Semantic Versioning](https://semver.org/lang/de/): MAJOR.MINOR.PATCH.
Neue Seiten und Funktionen erhöhen MINOR, reine Fehlerbehebungen PATCH.
Die Nummer steht in `src/AppConfig.h` (`FW_VERSION`), wird auf der Systemseite und in der
Weboberfläche angezeigt, und jede Version hat in git ein Tag `vX.Y.Z`.

## 0.18.0 – 2026-12-28

- Das Display fordert sein Signal-K-Token selbst an: Verlangt der Server eine Anmeldung, schickt es eine
  Zugriffsanfrage; nach der Genehmigung in Signal K (Security → Access Requests) holt es das Token ab,
  speichert es und verbindet sich ohne Neustart. Von Hand über „Zugriff anfordern“ (Reiter Netzwerk),
  zum Beispiel für das Schreibrecht der Ankerbefehle. Eine laufende Anfrage übersteht einen Neustart

## 0.17.0 – 2026-12-26

- Forecast: Zeitraum auch 12 Stunden (Menütaste 12/24/48/72 H, Zeitmarken alle 2 Stunden)
- Forecast: zwei statt vier Vorhersagen als Text, für die Hälfte und das Ende des Zeitraums, je eine Zeile
  mit Komma getrennt: Richtung, Wind-Böen, Bft, Temperatur, Wetter, Luftdruck (entfällt, wenn der Platz fehlt)
- README auf den aktuellen Stand gebracht, Bild der eigenen Seiten (`docs/eigene-seiten.png`)

## 0.16.0 – 2026-12-24

- Forecast: Zeile mit Sonnenaufgang (SA), Sonnenuntergang (SU), Mondaufgang (MA) und Monduntergang (MU)
  für den gewählten Ort, jeweils das nächste Ereignis ab jetzt. Auf dem Gerät berechnet
  (`src/RiseSet.*`), geht auch ohne Internet; Abweichung zum US Naval Observatory unter 1 Minute

## 0.15.1 – 2026-12-24

- SelectValue: In der Werteliste zeigt die Fußleiste jetzt, was die beiden Tasten tun, statt der Punkte
  OK/AB/AUF/</ENDE, die sich mit den Tasten nicht ansteuern ließen

## 0.15.0 – 2026-12-24

- Neue Seite **SelectValue**: ein großer Einzelwert, direkt am Display ausgewählt. Menütaste WERT öffnet
  die Liste aller Werte des Signal-K-Servers als Baum mit aktuellem Wert; Links = weiter, Links lang =
  wählen, Rechts = zurück. Zahlen, Texte und Schalter, Einheiten nach den Einstellungen; meldet, wenn vom
  Server kein neuer Wert mehr kommt. Auswahl bleibt über Neustart erhalten, je Seite ein eigener Wert
- Forecast: Windachse mit Beaufort-Skala (Linien an den Bft-Grenzen, Kurve weiter linear in Knoten)
- Tides: Höhenachse mit Meterskala (runde Schritte, gepunktete Linien) statt nur Höchst- und Tiefstwert
- Tides: Helgoland hatte eine falsche BSH-Kennung („unknown gauge“, Daten veralteten); richtig ist
  `helgoland_binnenhafen`, die alte Kennung in gespeicherten Konfigurationen wird mit umgesetzt
- Displaylicht: Ausgang für MOSFET IRF3708 ausgelegt (PWM 1 kHz / 14 Bit statt 20 kHz / 11 Bit),
  Schaltplan und Prüfschritte in `docs/displaylicht.md`

## 0.14.0 – 2026-12-20

- Offline: Daten aus dem Netz bleiben gespeichert, bis neue kommen
  - Karte: jedes geladene Bild im Flash, je Zoomstufe eine Datei (`/map/z<zoom>.bin`, je 20 kB).
    Ohne Netz zeigt die Seite das gespeicherte Bild („offline map“), solange die Position darauf liegt;
    ein gespeichertes Bild, das die Position abdeckt, wird ohne Abruf beim Server verwendet
  - Uhrzeit: Zeit aus dem Internet (NTP) bzw. ohne Internet von Signal K (ab 2025 plausibel) wird in
    die Echtzeituhr des Boards (PCF85063) geschrieben; nach einem Neustart ohne Netz stimmt die Uhr
  - Gezeiten und Wetter waren schon gespeichert (`/tides.json`, `/weather.json`)
- Kopfzeile: Datum und Uhrzeit immer aktuell (aus 0.13.2, nicht einzeln veröffentlicht): Systemuhr
  (NTP oder Echtzeituhr) vor navigation.datetime von Signal K; die feste Demo-Zeit „12:00 01.01.2024“
  entfällt, auch mit Demodaten (Kopfzeile in `lib/obp60/OBP60Extensions.cpp`). (Korrektur
  2026-12-24: Das am Display gesehene Datum 01.01.2022 war die Demo-Zeit des OBP60-Codes, nicht der Server)
- `/api/state` zeigt unter `sys` die Uhren (`clock`, `rtc`, `skTime`)

## 0.13.1 – 2026-12-19

- Demo-Position (Ankerseiten, Karte) 100 m weiter östlich: 53.6697 N, 6.9989 E

## 0.13.0 – 2026-12-19

- Neue Seite **AnchorMap**: Ankerwache des Geräts (wie AnchorWatch) auf der Seekarte, Anker
  in der Mitte, Alarmkreis, Spur, Boot mit Steuerkurs, Zoom passt sich dem Radius an,
  Zustand, Abstand, Radius und Maximum oben rechts; Tasten DROP/RAISE, R −, R +. Position aus
  Signal K (navigation.position) oder Demo. Bei Alarm springt die Anzeige auf AnchorMap,
  wenn es keine Seite AnchorWatch gibt
- Ankerwache startet wieder mit **Anker unten**: ein gesetzter Anker bleibt über einen
  Neustart erhalten, damit ein Stromausfall vor Anker die Wache nicht abschaltet; die Demo
  startet mit gesetztem Anker
- Fluid-Seite: oben links steht der eingestellte Tankinhalt (Diesel, Wasser …) statt „Fluid“
- Karte: Hinweis „Pfeil 10 min“ entfernt (der Pfeil bleibt)

## 0.12.0 – 2026-12-19

- Karte: der Pfeil zeigt, wo das Boot in **10 Minuten** ist (Kurs und Fahrt über Grund,
  COG/SOG; ohne COG der Steuerkurs). Ohne Fahrt bleibt ein kurzer Strich in Richtung des
  Steuerkurses. Hinweis „Pfeil 10 min“ neben der Zoomstufe
- Zoomstufe und andere Seiteneinstellungen gehen bei einem Neustart nicht mehr verloren
  (Speichern vor jedem Neustart, nicht nur alle 5 Sekunden)
- Ankerwache startet immer mit **Anker oben** (auch im Demo-Betrieb und beim Plugin-Demo);
  die Wache beginnt mit DROP, der Radius bleibt gespeichert
- Vorgaben in der Firmware: Wetterorte Helgoland, Cuxhaven, Emden, Norderney; Gezeitenorte
  Helgoland, Borkum, Knock, Langeoog, Norderney, Wangerooge, Vlissingen

## 0.11.0 – 2026-12-19

- Neue Seite **Map**: Karte vom Maps Converter der Open Boat Projects (OpenStreetMap +
  OpenSeaMap und andere, als Schwarzweißbild), eigene Position in der Mitte, Strich in
  Kursrichtung, Maßstab, Menütasten ZOOM − / ZOOM + (8 bis 17). Einstellungen > Karte: Server,
  Kartentyp, Rasterung. Demo-Position (auch der Ankerseiten) vor der Hafeneinfahrt Juist
- **Toter Bereich** auf den Windseiten Wind, WindRose und WindRoseFlex: der Sektor beidseits
  vom Bug, der nur durch Kreuzen erreichbar ist, schraffiert. Einstellung „Am-Wind-Winkel“
  (Vorgabe 40°, 0 = aus)
- WLAN des Bootes fest in der Firmware (Datei `src/wifi_secrets.h`, nicht im Repo): wird
  genommen, wenn die Konfiguration kein WLAN hat oder das eingestellte nicht erreichbar ist
- Sicherheitsmodus: nach drei Abstürzen hintereinander Start ohne Karte, Gezeiten und Wetter
  auf der Systemseite, damit das Gerät erreichbar bleibt
- Startmeldungen und WLAN-Status auf der seriellen Schnittstelle

## 0.10.0 – 2026-12-17

- Neue Seite **Forecast** (Wettervorhersage im Stil der Gezeitenseite): Wind, Böen,
  Richtungspfeile, Luftdruck und Regen als Kurve über 24/48/72 Stunden (Menütaste), darunter
  Wind jetzt mit Beaufort, Wetter, Temperatur, Druck mit 3-Stunden-Tendenz und vier spätere
  Zeiten. Orte in der Weboberfläche (Einstellungen > Wetter), dazu „Boot (GPS)“ aus Signal K.
  Daten: Open-Meteo, stündlich abgerufen und auf dem Gerät gespeichert
- Gezeiten: **niederländische Pegel** von Rijkswaterstaat (101 Pegel, astronomische Hoch- und
  Niedrigwasser ohne Windstau, Höhen über NAP, 14 Tage), Zeile `Name; rws:Kennung`, in der
  Weboberfläche aus der Pegelliste wählbar

## 0.9.0 – 2026-12-17

- Gezeiten: neue Quelle **BSH-Wasserstandsvorhersage** (Bundesamt für Seeschifffahrt und
  Hydrographie, CC BY 4.0) für 82 Pegel an Nordsee, Elbe, Weser und Ems: amtliche Hoch- und
  Niedrigwasser mit Windstau, ca. 5 Tage, Höhen über Seekartennull (SKN). Zeile
  `Name; bsh:Kennung`, in der Weboberfläche aus einer Liste wählbar. Für Cuxhaven lag Open-Meteo
  rund 1½ Stunden daneben; mit BSH stimmen Zeiten und Höhen mit der BSH-Vorhersage überein
- Voreinstellung jetzt BSH-Pegel Helgoland und Cuxhaven; Open-Meteo bleibt für Orte ohne Pegel
- Ortsnamen mit Umlauten auf der Gezeitenseite, Quellenhinweis „Daten (c) BSH“

## 0.8.0 – 2026-12-17

- Neue Seite **Tides** (Gezeiten): Kurve der nächsten 24 Stunden mit Hoch- und Niedrigwasser,
  aktueller Wasserstand (steigend/fallend) und die nächsten vier HW/NW mit Wochentag und Höhe.
  Menütaste **ORT** wechselt den Ort (gemerkt über Neustart)
- Orte in der Weboberfläche (Einstellungen > Gezeiten, „Name; Breite; Länge“, bis 8 Orte),
  Daten von **Open-Meteo** (Rechenmodell inkl. Windstau, Höhen zu MSL, kein Konto nötig):
  braucht Internet über das Bord-WLAN, lädt alle 6 h für 8 Tage und speichert auf dem Gerät
  (`/tides.json`), läuft also offline weiter. Grobes Raster: in Flussmündungen und Häfen
  ungenau (Cuxhaven: Rechenpunkt bei Neuwerk) – nicht für die Navigation
- Zusätzlich Ort **„Boot (Signal K)“**, wenn auf dem Server das Plugin *signalk-tides* läuft
  (`/signalk/v2/api/resources/tides`, 7 Tage, Höhen zum Kartennull der Station)
- Uhrzeit auch aus dem Internet (NTP), wenn Signal K keine GPS-Zeit liefert

## 0.7.0 – 2026-12-17

- Windseiten (Wind, WindPlot, WindRose, WindRoseFlex): gemeinsamer Max-Wert des scheinbaren Winds
  auf Taste 6 der Fußzeile („MAX 14“, ganze Zahl in der eingestellten Windeinheit). Taste wählen
  (Links kurz) und auslösen (Links lang) setzt ihn zurück; der Wert gilt für alle Windseiten und
  läuft auch weiter, wenn eine andere Seite gezeigt wird (nach Neustart leer)
- Max-Werte AWS/TWS rechnet die Firmware selbst; die OBP60-Funktion ließ sich nicht zurücksetzen
- Ankeralarm im Hintergrund erneut geprüft: löst aus und springt auf die Ankerseite, auch wenn
  gerade eine andere Seite gezeigt wird

## 0.6.2 – 2026-12-17

- Tastentöne angenehmer: 1200 Hz (vorher 2500), Auslösen 1600 Hz, Fehler 600 Hz, 50 ms mit
  weicherem Ein- und Ausblenden; der Ankeralarm bleibt hoch und laut
- Nicht jeder Tastenton war zu hören: der Verstärker läuft jetzt 150 ms an und bleibt 30 s nach dem
  letzten Ton an, muss also beim Bedienen nicht ständig neu starten

## 0.6.1 – 2026-12-17

- Tastentöne waren nicht zu hören (der Ankeralarm schon): der Verstärker bekam nach dem Einschalten
  nur 10 ms, der Tastenton dauerte 15 ms. Jetzt 80 ms Anlaufzeit, der Verstärker bleibt 3 s nach dem
  letzten Ton an, und der Tastenton dauert 40 ms

## 0.6.0 – 2026-12-17

- Seite **SkyView**: Demo-Satelliten mit „useSimuData“ (11 Satelliten, Himmel dreht sich langsam,
  SNR nach Höhe); echte Satelliten von Signal K ersetzen sie
- SkyView: Lage der Satelliten korrigiert (Zenit in der Mitte, Horizont am Rand, Osten rechts;
  die übernommene OBP60-Rechnung hatte den Zenit am Rand und Ost/West vertauscht)
- Ankerseiten: GPS-Position des Boots oben links (Grad, Minuten), ohne Position „no GPS“
- Startseite: Tabellenlinien zwischen Tasten und Spalten

## 0.5.0 – 2026-12-17

- Neue **Startseite** mit Tastenerklärung: **Rechts** (Taste KEY) kurz = nächste Seite, lang =
  Systemseite; **Links** (Taste BOOT) kurz = nächster Menüpunkt, lang = Menüpunkt auslösen;
  Menüpunkte = Felder der Fußzeile. Sie bleibt stehen, bis eine Taste gedrückt wird (die Taste
  bewirkt sonst nichts); ein Ankeralarm schaltet sofort auf seine Seite
- Tasten heißen jetzt überall Rechts/Links (Systemseite, Seite Light, Weboberfläche)
- Umlaute auf dem Display: die Schriften enthalten sie (Latin-1, um 0x20 verschoben)

## 0.4.0 – 2026-12-17

- Seite **AnchorSignalK** mit Menütasten **DROP/RAISE**, **R −**, **R +**: die Befehle gehen an das
  Signal-K-Plugin „Anchor Alarm“ (`/plugins/anchoralarm/dropAnchor`, `setRadius`, `raiseAnchor`);
  DROP setzt den Anker am Bug (berechnet das Plugin) und gleich den Radius. Die Antwort des Servers
  steht kurz unten auf der Seite. Bei Zugriffsschutz braucht das Gerät ein Token mit Schreibrecht
- Weboberfläche: dieselben Befehle für den Signal-K-Anker in der Karte „Anker“
- Ankeralarm quittieren: der Ton bleibt aus, bis der Alarm vorbei ist; erst ein neuer Alarm piept
  wieder (vorher: 3 Minuten stumm)

## 0.3.0 – 2026-12-17

- Neue Seite **AnchorWatch**: Ankerwache, die das Gerät selbst rechnet. Anker werfen/lichten und
  Alarmradius auf der Seite (DROP/RAISE, R −, R +) oder in der Weboberfläche; Ankerpunkt und Radius
  bleiben nach einem Neustart erhalten
- Neue Seite **AnchorSignalK**: zeigt den Ankeralarm des Signal-K-Plugins „Anchor Alarm“
  (`navigation.anchor.position`, `maxRadius`, `currentRadius`) und piept zusätzlich
- Beide: Kreisdarstellung Norden oben mit Alarmradius, Spur der letzten 2 h, Boot nach Steuerkurs,
  Abstand, größter Abstand, Peilung zum Anker, Tiefe, Wind
- Alarm läuft im Hintergrund: Ton alle 2 s, Display springt auf die Ankerseite, jede Taste schaltet
  den Ton für 3 min ab; Alarm auch bei GPS-Ausfall (30 s ohne Position)
- Demowerte bei „Simulationsdaten anzeigen“, solange der Server keine Position liefert
- Weboberfläche: Karte „Anker“ im Reiter Seiten, Hinweise zu einzelnen Seitentypen
- Versionierung mit CHANGELOG und git-Tags

## 0.2.0 – 2026-12-17

- Töne über den Lautsprecher (ES8311), Tastenton, Lautstärke einstellbar
- Neue Tastenbelegung: KEY kurz/lang = Seite/Systemseite, BOOT kurz/lang = Menüpunkt wählen/auslösen
- Update über WLAN (Weboberfläche, ArduinoOTA)
- WLAN-Rückfall: Systemseite automatisch, Pause der Suche, solange ein Handy am eigenen WLAN hängt
- Neue Seite **PowerHistory**: drei Werte (Ladezustand, Batteriestrom, Solarpanel-Spannung)
  als Verlauf über 1/4/8/24 h; Demowerte mit 4 h Vorlauf bei „Simulationsdaten anzeigen“
- Neue Seite **Light**: Displaylicht an GPIO17 schalten und dimmen (PWM), auch über die Weboberfläche

## 0.1.0 – 2026-12-16

- Erste Version: OBP60-Seiten mit Werten vom Signal-K-Server, Weboberfläche zur Konfiguration,
  WLAN mit eigenem Access Point als Rückfallebene
