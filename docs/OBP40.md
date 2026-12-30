# Signal-K-Display auf dem OBP40 – Anleitung

Für das OBP40 V1 (Elecrow CrowPanel 4.2: ESP32-S3-N8R8, E-Paper 400 × 300). Stand: Release 4.
Die allgemeine Bedienung (Seiten, Werte, Weboberfläche) steht in der [README](../README.md).

**So sieht es aus** – lasst euch von meinem alten Display nicht abschrecken:

<img src="obp40-karte.png" width="500" alt="Vollbildkarte mit AIS auf dem OBP40">

*Bildschirmbild vom Gerät. Karte © OpenStreetMap-Mitwirkende, OpenSeaMap.*

> **Kein Navigationsgerät.** Karte und AIS-Anzeige kommen verzögert und sind keine Kollisionswarnung.

## Einspielen

**Über WLAN** (von dieser Firmware oder von der OBP60/OBP40-Originalfirmware): Weboberfläche des Geräts
öffnen → System → Firmware-Update → `obp40-signalk-firmware.bin` hochladen. Die Originalfirmware warnt
„different type: obp40_signalk“; das ist dabei normal. Das Gerät startet danach neu.

**Über USB** (aus dem Quellcode): `pio run -e obp40 -t upload`. Vorher den Flash sichern:
`esptool read_flash 0 0x800000 sicherung.bin`.

### Zurück zur vorherigen Firmware

EXIT gedrückt halten und einschalten (2 s halten). Das startet die Firmware im zweiten Speicherplatz, also
immer **die davor eingespielte**. Nach einem weiteren Update ist das nicht mehr die Originalfirmware.
Dieser Weg ist auf dem Gerät noch nicht erprobt.

## Erste Einrichtung

1. Ohne bekanntes WLAN öffnet das Gerät ein eigenes WLAN **obp40** (Passwort **rlcd4242**).
2. `http://192.168.4.1` öffnen → **Netzwerk**: Bord-WLAN und Passwort eintragen, Signal-K-Server prüfen.
3. Verlangt der Server eine Anmeldung: in Signal K unter *Security → Access Requests* genehmigen.
4. Danach ist das Gerät unter `http://obp40.local` erreichbar (bei anderem Gerätenamen entsprechend).

Bitte das Standard-Passwort ändern.

## Tasten

| Taste | Funktion |
| --- | --- |
| Drehrad vor / zurück | nächste / vorige Seite; in der Werteliste: Zeile |
| Drehrad drücken | gewählten Menüpunkt auslösen |
| MENU kurz | nächsten Menüpunkt wählen |
| MENU lang | Systemseite |
| EXIT | Auswahl aufheben; in der Werteliste: eine Ebene zurück |

## Kartenseite

Menüpunkte: `ZOOM -`, `ZOOM +` (8 bis 17), `AIS` und `AUTO`. Die Karte kommt vom eingestellten Kartenserver;
ohne Verbindung wird das zuletzt geladene Bild gezeigt.

**Ohne Kartenserver:** Das ist beim OBP40 die Voreinstellung (Server `osm`); wer schon gespeicherte
Einstellungen hat, stellt den Server selbst auf `osm`. Flüsse und Seen erscheinen dabei grau mit schwarzer Uferlinie, Straßen sind ausgeblendet
(Nummernschilder, Namen und Brückenränder können stehen bleiben).
 Das Gerät holt die Kacheln dann selbst bei OpenStreetMap
und OpenSeaMap (nur Kartentyp 1), nennt sich dabei ehrlich, speichert bis zu 80 Kacheln und erneuert sie
nach 30 Tagen. Geladen wird nur, was angezeigt wird. Der Kartenvermerk steht unten rechts, nach
dem Öffnen der Karte 5 Sekunden lang und danach im Wechsel mit den Schiffstafeln
([Attributionsregeln](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines);
Kartendaten unter ODbL, https://www.openstreetmap.org/copyright).

### Auto-Zoom

`AUTO` schaltet ihn ein und aus, deine Position bleibt in der Mitte. Er zoomt so weit heraus, dass alle
fahrenden Schiffe im Umkreis von 20 km zu sehen sind (Zoom 11 bis 14, ohne Verkehr 12), höchstens einmal
pro Minute. War er 7 Minuten näher als Zoom 12, weitet er sich wieder. Nach `ZOOM -` / `ZOOM +`
übernimmt er nach 7 Minuten wieder.

### AIS

| Stufe | Anzeige |
| --- | --- |
| AIS aus | keine Schiffe |
| AIS ein | fahrende Schiffe (ab ca. 1 kn) |
| AIS alle | zusätzlich liegende Schiffe |

- **Fahrend:** Dreieck in Kursrichtung, Linie = Weg der nächsten 2 Minuten, Name ab Zoom 13.
- **Liegend:** hohle Raute, Name ab Zoom 15.
- **Spur:** Kette aus Ringen, bis zu 30 Minuten zurück. Sie beginnt nach jedem Neustart leer.
- **Untere Zeile:** alle 4 s eine Tafel zum nächsten fahrenden Schiff: Name, Ziel, Maße und Tiefgang,
  Nationalität, Entfernung mit Richtung, Fahrt und Kurs.
  AIS sendet nur ein Ziel; „von“ erscheint nur, wenn an Bord „A-B“ eingegeben wurde.
- **Kein Schiff fährt:** grau die Namen der letzten drei, die gefahren sind.

Der Signal-K-Server muss die AIS-Ziele liefern (`/signalk/v1/api/vessels`). Das Gerät holt sie alle
10 s bei angezeigter Karte, sonst alle 20 s.

## Einstellungen für das OBP40

Weboberfläche → **Einstellungen**, danach „Speichern & Neustart“.

| Einstellung | Wirkung |
| --- | --- |
| Kopfzeile und Tastenbeschriftung ausblenden nach Sekunden (0 = nie) | nach dieser Zeit ohne Taste verschwinden beide Leisten; die Karte füllt dann den Bildschirm. Ein Tastendruck holt sie zurück und wirkt wie gewohnt |
| (dieselbe Zeit, doppelt) | nach der doppelten Zeit verschwinden auf der Karte auch Spuren, Schiffsnamen, Zoomangabe, Maßstab, Schiffstafeln und Kartenvermerk |
| Nach dem Start weißes Bild | statt der Startseite bleibt das Display bis zum ersten Tastendruck weiß |

## E-Paper und Schattenbilder

Das Display wird nur bei geändertem Bild aufgefrischt, voll nach einem Seitenwechsel und spätestens alle
3 Minuten bzw. 120 Teilauffrischungen. Kurze Reste beim Wechsel der unteren Zeile sind möglich. Ein lange
unverändert gezeigtes Bild kann sich festsetzen und bleibt dann als bräunlicher Schatten sichtbar.

## Fehlersuche

- `http://obp40.local/log`: Meldungen, auch von vor einem Neustart oder Absturz (beim Ausschalten weg).
- „no GPS position“ auf der Karte: Es kommt keine Position an, z. B. während Signal K neu verbindet.

## Stand der Erprobung

Auf einem OBP40 gelaufen: Update über WLAN, WLAN, Signal K, Kartenseite mit AIS. Tasten, Ton, der Rückweg
und das Flashen über USB sind nicht systematisch geprüft. Ein Akku-Langzeittest fehlt.

## Fotos

Platine des OBP40 von oben:

<img src="obp40-platine.jpg" width="400" alt="Platine an der Oberkante des OBP40">

Schattenbilder auf dem E-Paper, vorher und danach. Das goldfarbene Bild im Hintergrund
stammt noch von der ursprünglichen Firmware und ist auch danach vorhanden.

<img src="obp40-schatten-vorher.jpg" width="400" alt="Schattenbilder vorher"> <img src="obp40-schatten-danach.jpg" width="400" alt="Schattenbilder danach">

Kompassseite und Karte am Gerät (die Kartenaufnahme zeigt noch den Stand mit Straßen):

<img src="obp40-kompass.jpg" width="400" alt="Kompassseite auf dem OBP40"> <img src="obp40-karte-geraet.jpg" width="400" alt="Karte mit AIS auf dem OBP40">
