# Displaylicht: LED-Filament mit IRF3708

Die Firmware dimmt über **GPIO17** (PWM 1 kHz, 10 Stufen). GPIO17 steuert nur das Gate des MOSFET –
die LED nie direkt an einen GPIO anschließen.

**Annahme:** LED-Filament für etwa 3 V, einzeln oder mehrere parallel. Filamente gibt es auch mit 12 V und
für 60 V und mehr; die leuchten an 3,3 V nicht. Vor dem Aufbau Spannung und Nennstrom des Filaments prüfen.

## Schaltung

```
 P1 Pin 1  (3V3) ----[ R1 10 Ω, 0,5 W ]----  + Filament -  ----  Drain  (IRF3708, Mitte + Fahne)

 P1 Pin 13 (GPIO17) --[ R2 100 Ω ]--+------------------------  Gate
                                    |
                                 [ R3 10 kΩ ]
                                    |
 P1 Pin 3 oder 4 (GND) -------------+------------------------  Source
```

| Teil | Wert | Aufgabe |
| --- | --- | --- |
| Q1 | IRF3708 | schaltet die Minusseite des Filaments |
| R1 | 10 Ω, 0,5 W | begrenzt den LED-Strom |
| R2 | 100 Ω | begrenzt den Ladestrom des Gates, schützt GPIO17 |
| R3 | 10 kΩ | hält das Licht aus, solange das Board startet |

**Anschlüsse des IRF3708** (TO-220, Beschriftung nach vorn, Beine nach unten): links Gate, Mitte Drain,
rechts Source. Die Metallfahne ist mit Drain verbunden.

**Stiftleiste P1** (2 × 8, aus dem Waveshare-Schaltplan):

| Pin | Signal | | Pin | Signal |
| --- | --- | --- | --- | --- |
| 1 | **3V3** | | 2 | VBUS (5 V nur mit USB-Kabel) |
| 3 | **GND** | | 4 | **GND** |
| 5 | GPIO0 (BOOT) | | 6 | USB_N |
| 7 | GPIO1 | | 8 | USB_P |
| 9 | GPIO2 | | 10 | GPIO43 |
| 11 | GPIO3 | | 12 | GPIO44 |
| 13 | **GPIO17** | | 14 | GPIO13 (SDA) |
| 15 | GPIO18 (KEY) | | 16 | GPIO14 (SCL) |

VBUS nicht für das Licht verwenden: Im Akkubetrieb liegt dort keine Spannung an.

## Vorwiderstand R1

`I = (3,3 V − Vf) / R1`, Vf = Spannung am leuchtenden Filament.

| Vf | R1 = 10 Ω | R1 = 4,7 Ω |
| --- | --- | --- |
| 2,7 V | 60 mA | 128 mA |
| 2,9 V | 40 mA | 85 mA |
| 3,0 V | 30 mA | 64 mA |

Mit 10 Ω anfangen. Ist es bei Stufe 10 zu dunkel, die Spannung an R1 messen (Strom = Spannung / R1) und
R1 erst dann verkleinern, höchstens bis zum Nennstrom des Filaments. Mehrere parallele Filamente bekommen
je einen eigenen Vorwiderstand. Der LED-Strom kommt aus dem Akku des Displays und verkürzt die Laufzeit.

## Aufbau und Prüfung

1. Board ausschalten, USB abziehen.
2. Pin 1 der Stiftleiste am Platinenaufdruck suchen. Mit eingeschaltetem Board nachmessen:
   Pin 1 gegen Pin 3 = 3,3 V. Dann wieder ausschalten.
3. Schaltung aufbauen, noch ohne Filament. Mit dem Ohmmeter prüfen: kein Kurzschluss zwischen 3V3 und GND,
   Gate gegen Source etwa 10 kΩ.
4. Filament anschließen. Leuchtet es nicht, zuerst die Polung prüfen.
5. Einschalten. Das Filament bleibt beim Start dunkel, wenn das Licht zuletzt aus war.
6. Seite **Light**: `ON`, dann mit `-` und `+` alle 10 Stufen durchgehen.
7. Nach 5 Minuten auf Stufe 10 dürfen MOSFET und R1 höchstens handwarm sein.

## Einbau

- Fahne und Beine des IRF3708 isolieren (Schrumpfschlauch). Kein Kontakt zum Gehäuse, zum Rumpf oder zu
  einer Schraube, die dorthin führt.
- Das Licht wird nur aus dem Display versorgt. Keine Verbindung zu Plus oder Minus des Bordnetzes herstellen.
- Beim Befestigen des Filaments keinen Druck auf das Display ausüben.

## Warum der IRF3708 passt

Er ist mit 2,8 V am Gate spezifiziert (höchstens 29 mΩ), der GPIO liefert 3,3 V. Viele andere MOSFETs, etwa
der IRFZ44N, brauchen 10 V und sind hier ungeeignet. Die Gate-Ladung von 24 nC ist groß, deshalb 1 kHz
PWM statt früher 20 kHz: Bei 20 kHz wären die Impulse der untersten Stufen kürzer als die Schaltzeit.

Quellen: [Datenblatt IRF3708](https://www.mikrocontroller.net/attachment/421392/irf3708.pdf),
[Schaltplan des Boards](https://files.waveshare.com/wiki/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2-schematic.pdf).
Noch nicht mit einem echten Filament aufgebaut und gemessen.
