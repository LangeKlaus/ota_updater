#pragma once

// ============================================================
//  ESP32 OTA Updater - Konfiguration
// ============================================================

// ---------- WLAN-Modus ----------
// 0 = Station-Modus: ESP32 verbindet sich mit deinem WLAN
// 1 = Access-Point-Modus: ESP32 spannt ein eigenes WLAN auf
#define WIFI_AP_ONLY            0

// Wenn die Verbindung im Station-Modus fehlschlägt, automatisch
// einen eigenen Access Point starten (1 = ja, 0 = nein, weiter versuchen)
#define WIFI_AP_FALLBACK        1

// ---------- Station-Modus (dein WLAN) ----------
#define WIFI_SSID               "MeinWLAN"
#define WIFI_PASSWORD           "MeinPasswort"
#define WIFI_CONNECT_TIMEOUT_MS 20000   // Max. Wartezeit auf Verbindung

// Hostname im Netzwerk (erreichbar auch als http://<HOSTNAME>.local)
#define WIFI_HOSTNAME           "esp32-updater"

// Feste IP statt DHCP (1 = aktiv)
#define USE_STATIC_IP           0
#define STATIC_IP_ADDR          192, 168, 1, 50
#define STATIC_GATEWAY          192, 168, 1, 1
#define STATIC_SUBNET           255, 255, 255, 0
#define STATIC_DNS              192, 168, 1, 1

// ---------- Access-Point-Modus ----------
#define AP_SSID                 "ESP32-Updater"
#define AP_PASSWORD             "12345678"   // mind. 8 Zeichen, "" = offenes WLAN
#define AP_CHANNEL              1
// Der AP ist dann unter http://192.168.4.1 erreichbar

// ---------- Weboberfläche ----------
#define WEB_PORT                80

// Passwortschutz der Weboberfläche (HTTP Basic Auth)
#define OTA_AUTH_ENABLED        1
#define OTA_USERNAME            "admin"
#define OTA_PASSWORD            "update"

// ---------- Sonstiges ----------
// Anzeigename des Boards auf der Weboberfläche (frei wählbar)
#define BOARD_NAME              "WT32-ETH01"

#define SERIAL_BAUD             115200
#define REBOOT_DELAY_MS         1500    // Wartezeit bis Neustart nach erfolgreichem Update
