# Herkunft der Dateien in diesem Ordner

Quelle: https://github.com/norbert-walter/esp32-nmea2000-obp60, Ordner `lib/obp60task`,
Stand 251f11b vom 2026-11-27. Lizenz GPL-2.0.

Unverändert übernommen: alle `Page*.cpp` außer PageSkyView.cpp, `OBP60Formatter.cpp`, `OBPcharts.*`,
`OBPDataOperations.*`, `OBPRingBuffer.tpp`, `movingAvg.*`, `Graphics.*`, `fonts/`, `images/`.

Geändert:
- `PageSkyView.cpp` – Ausgabe des FreeRTOS-Tasknamens im Konstruktor entfernt; Lage der Satelliten
  korrigiert (Zenit in der Mitte, Horizont am Rand, Osten rechts; vorher Zenit am Rand und Ost/West vertauscht)
- `OBPRingBuffer.h` – Speicher aus dem normalen Heap, falls kein PSRAM verfügbar ist
- `Pagedata.h` – unverändert

Neu geschrieben (Ersatz für Teile des Gateways bzw. der OBP60-Hardware):
- `GwApi.h` – BoatValue, Konfiguration, Logger; gefüllt aus Signal K
- `OBP60Extensions.h/.cpp` – Textfunktionen, Kopf- und Fußzeile, Grafiken aus dem Original;
  Hardwarefunktionen entfernt, Statuszeile und Tastenleiste angepasst;
  `buzzer()` ruft `buzzerHook` auf, den `src/Audio.*` setzt (Töne über den ES8311, 2026-12-17);
  Kopfzeile zeigt Datum und Uhrzeit auch mit Demodaten echt (`formatValue(..., true)`, 2026-12-20)
- `ObpDisplay.h` – 1-Bit-Bildspeicher mit den von den Seiten benutzten GxEPD2-Aufrufen
- `OBP60Hardware.h`, `LedSpiTask.h`, `obp60task.h`, `GwSynchronized.h`, `GwXDRMappings.h`, `N2kMessages.h`

Nicht übernommen: PageNavigation, PageDigitalOut, PageAlarm, PageSystem, OBPAlarms, Sensor-Task.
