# Änderungen

Versionsnummern nach [Semantic Versioning](https://semver.org/lang/de/): MAJOR.MINOR.PATCH.
Neue Seiten und Funktionen erhöhen MINOR, reine Fehlerbehebungen PATCH.
Die Nummer steht in `src/AppConfig.h` (`FW_VERSION`), wird auf der Systemseite und in der
Weboberfläche angezeigt, und jede Version hat in git ein Tag `vX.Y.Z`.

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
