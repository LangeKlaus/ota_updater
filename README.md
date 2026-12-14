# ESP32 OTA Updater

Minimaler OTA-Updater für den ESP32 (getestet auf dem **WT32-ETH01**). Nach dem Flashen startet der ESP32 eine Weboberfläche, über die eine neue, kompilierte Firmware (`.bin`) per Browser hochgeladen wird. Alle Einstellungen (WLAN, Access Point, feste IP, Passwortschutz) stehen in einer einzigen Datei: `config.h`.

## Funktionen

- Weboberfläche mit Drag & Drop, Fortschrittsbalken und Statusmeldung
- WLAN im Station-Modus, optional mit festem IP-Adresse statt DHCP
- Eigener Access Point, entweder dauerhaft oder automatisch als Fallback, wenn die WLAN-Verbindung fehlschlägt
- Erreichbar über IP-Adresse oder per mDNS (`http://<hostname>.local`)
- Passwortschutz per HTTP Basic Auth (abschaltbar)
- Prüfung des Firmware-Headers (Magic Byte `0xE9`), damit keine falschen Dateien geflasht werden
- Automatischer Neustart nach erfolgreichem Update
- Anzeige von Board, Chip, Flash-Größe, maximaler Firmware-Größe und freiem Heap

## Projektstruktur

```
esp32-ota-updater/
├── README.md
├── .gitignore
└── ota_updater/
    ├── ota_updater.ino   # Programm: WLAN, Webserver, Update-Handler
    └── config.h          # Alle Einstellungen
```

Der Ordnername `ota_updater` muss mit dem Namen der `.ino`-Datei übereinstimmen, sonst öffnet die Arduino IDE den Sketch nicht.

## Voraussetzungen

- Arduino IDE (oder PlatformIO) mit installiertem **ESP32-Board-Paket** von Espressif
- Board: *ESP32 Dev Module*
- Partitionsschema mit zwei App-Slots (OTA). Alle Standard-Schemata der Arduino IDE erfüllen das.
- Es werden nur Bibliotheken des ESP32-Arduino-Cores verwendet (`WiFi`, `WebServer`, `ESPmDNS`, `Update`), eine zusätzliche Installation ist nicht nötig.

## Konfiguration (`config.h`)

| Einstellung | Bedeutung | Standard |
|---|---|---|
| `WIFI_AP_ONLY` | `0` = mit eigenem WLAN verbinden, `1` = nur Access Point | `0` |
| `WIFI_AP_FALLBACK` | Bei fehlgeschlagener Verbindung automatisch Access Point starten | `1` |
| `WIFI_SSID` / `WIFI_PASSWORD` | Zugangsdaten des WLANs | `MeinWLAN` / `MeinPasswort` |
| `WIFI_CONNECT_TIMEOUT_MS` | Maximale Wartezeit auf die Verbindung | `20000` |
| `WIFI_HOSTNAME` | Hostname im Netzwerk, auch für mDNS | `esp32-updater` |
| `USE_STATIC_IP` | `1` = feste IP statt DHCP | `0` |
| `STATIC_IP_ADDR`, `STATIC_GATEWAY`, `STATIC_SUBNET`, `STATIC_DNS` | Netzwerkdaten bei fester IP | `192.168.1.x` |
| `AP_SSID` / `AP_PASSWORD` / `AP_CHANNEL` | Daten des Access Points (Passwort mind. 8 Zeichen, `""` = offen) | `ESP32-Updater` / `12345678` / `1` |
| `WEB_PORT` | Port des Webservers | `80` |
| `OTA_AUTH_ENABLED` | Passwortschutz der Weboberfläche | `1` |
| `OTA_USERNAME` / `OTA_PASSWORD` | Zugangsdaten der Weboberfläche | `admin` / `update` |
| `BOARD_NAME` | Anzeigename des Boards auf der Weboberfläche | `WT32-ETH01` |
| `SERIAL_BAUD` | Baudrate der seriellen Ausgabe | `115200` |
| `REBOOT_DELAY_MS` | Wartezeit bis zum Neustart nach dem Update | `1500` |

> **Wichtig:** Ändere vor dem Einsatz die Standardpasswörter und trage deine echten WLAN-Daten nur lokal ein. Committe sie nicht ins Repository.

## Verwendung

1. `config.h` anpassen (mindestens `WIFI_SSID` und `WIFI_PASSWORD`).
2. Sketch einmalig **per USB/UART** auf den ESP32 flashen.
3. Im Serial Monitor (115200 Baud) die IP-Adresse ablesen. Alternativ im Browser `http://esp32-updater.local` öffnen, im Access-Point-Modus `http://192.168.4.1`.
4. Mit den Zugangsdaten aus `config.h` anmelden.
5. Die Firmware-Datei auswählen oder in das Feld ziehen und auf **Firmware hochladen** klicken.
6. Nach erfolgreichem Upload startet der ESP32 automatisch neu.

### Welche `.bin` wird hochgeladen?

Die reine Anwendung, **nicht** Bootloader, Partitionstabelle oder ein komplettes Flash-Image:

- **Arduino IDE:** *Sketch → Kompilierte Binärdatei exportieren*, dann die Datei `<sketchname>.ino.bin` verwenden
- **PlatformIO:** `.pio/build/<env>/firmware.bin`

Nicht geeignet sind `*.bootloader.bin`, `*.partitions.bin` und `*.merged.bin`.

## Erstes Flashen des WT32-ETH01

Der WT32-ETH01 hat keine USB-Buchse und keine automatische Reset-Schaltung. Er wird über einen externen USB-UART-Adapter (3,3 V Pegel) geflasht:

| Adapter | WT32-ETH01 |
|---|---|
| TX | RXD |
| RX | TXD |
| GND | GND |
| 5 V oder 3,3 V | 5V bzw. 3V3 (ausreichend Strom für WLAN/Ethernet beachten) |

1. Drahtbrücke **IO0 an GND** setzen.
2. Board einschalten oder kurz **EN an GND** tippen, damit es im Download-Modus startet.
3. Sketch hochladen.
4. Brücke **IO0–GND wieder entfernen** und das Board neu starten.

Das ist nur für das erste Flashen nötig. Danach laufen Updates über die Weboberfläche.

## Wichtige Hinweise

- **Der Updater wird beim ersten OTA-Update überschrieben.** Die hochgeladene Firmware ersetzt ihn. Für weitere Updates per WLAN muss der Update-Code (Webserver, `handleUpload`, `handleUpdateDone`) auch in der eigentlichen Firmware enthalten sein, sonst muss der Updater wieder per USB geflasht werden.
- **Keine Verschlüsselung.** Die Weboberfläche läuft über HTTP, HTTP Basic Auth überträgt die Zugangsdaten unverschlüsselt. Nur in vertrauenswürdigen Netzwerken einsetzen.
- Der Chip wird als `ESP32-D0WD-V3` angezeigt, weil das der Chip auf dem WT32-ETH01 ist. Der Board-Name lässt sich nicht auslesen und kommt aus `BOARD_NAME`.
- Der Updater nutzt derzeit nur WLAN, nicht den Ethernet-Port des WT32-ETH01.

## Fehlersuche

| Meldung / Problem | Ursache und Lösung |
|---|---|
| „Keine gueltige ESP32-Firmware (.bin), erstes Byte: 0xff“ | Es wurde eine `*.merged.bin` oder ein Flash-Dump hochgeladen. Stattdessen `<sketchname>.ino.bin` verwenden. |
| „… erstes Byte: 0xaa“ | Es wurde die Partitionstabelle hochgeladen. |
| Upload bricht ab, Fehler beim Schreiben | Firmware zu groß für den OTA-Slot. Die maximale Größe steht auf der Weboberfläche. Anderes Partitionsschema oder kleinere Firmware wählen. |
| „Connecting…“ beim Flashen hängt | IO0 nicht mit GND verbunden, kein EN-Reset durchgeführt oder TX/RX vertauscht. |
| Nach dem Flashen startet die Firmware nicht | Brücke IO0–GND ist noch gesetzt. |
| Weboberfläche nicht erreichbar | IP im Serial Monitor prüfen. Bei fehlgeschlagener WLAN-Verbindung öffnet sich der Access Point `AP_SSID` unter `http://192.168.4.1`. |
| Fehler „BOARD_NAME was not declared“ | Alte `config.h` ohne `BOARD_NAME`. Aktuelle `config.h` verwenden. Der Sketch enthält inzwischen einen Fallback. |

## Lizenz

MIT-Lizenz, siehe [LICENSE](LICENSE).
