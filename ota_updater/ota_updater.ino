/*
 * ESP32 OTA Updater
 * ------------------
 * Nach dem Flashen startet der ESP32 eine Weboberfläche, über die
 * eine neue, kompilierte .bin-Datei hochgeladen werden kann.
 * Alle Einstellungen (WLAN, Auth, IP, ...) stehen in config.h.
 *
 * Arduino IDE: Board "ESP32 Dev Module", Partition Scheme mit OTA
 * (z.B. "Default 4MB with spiffs") - das ist der Standard.
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include "config.h"

// Fallback, falls config.h noch keinen BOARD_NAME enthält
#ifndef BOARD_NAME
#define BOARD_NAME "ESP32"
#endif

WebServer server(WEB_PORT);

static bool     uploadAuthorized = true;
static String   uploadError      = "";
static bool     uploadDone       = false;
static bool     firstChunk       = true;
static uint32_t rebootAt         = 0;

// ---------------------------------------------------------------
//  HTML
// ---------------------------------------------------------------
static const char PAGE_HEAD[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP32 OTA Updater</title>
<style>
  :root { color-scheme: light dark; }
  body { font-family: system-ui, sans-serif; background:#f2f4f7; color:#1c1e21;
         display:flex; justify-content:center; padding:24px; margin:0; }
  @media (prefers-color-scheme: dark) {
    body { background:#15171a; color:#e8eaed; }
    .card { background:#1f2328 !important; }
    .info td { border-color:#30363d !important; }
    #drop { border-color:#444 !important; }
  }
  .card { background:#fff; max-width:460px; width:100%; border-radius:14px;
          padding:24px; box-shadow:0 2px 12px rgba(0,0,0,.12); }
  h1 { font-size:1.3rem; margin:0 0 16px; }
  .info { width:100%; border-collapse:collapse; margin-bottom:20px; font-size:.9rem; }
  .info td { padding:6px 0; border-bottom:1px solid #e3e6ea; }
  .info td:last-child { text-align:right; font-family:monospace; }
  #drop { border:2px dashed #b8bec6; border-radius:10px; padding:22px;
          text-align:center; cursor:pointer; margin-bottom:14px; }
  #drop.over { border-color:#2d7ff9; background:rgba(45,127,249,.08); }
  button { width:100%; padding:12px; border:0; border-radius:10px; font-size:1rem;
           background:#2d7ff9; color:#fff; cursor:pointer; }
  button:disabled { background:#9aa5b1; cursor:not-allowed; }
  .bar { height:12px; background:#dfe3e8; border-radius:6px; overflow:hidden;
         margin-top:16px; display:none; }
  .bar div { height:100%; width:0; background:#2d7ff9; transition:width .15s; }
  #msg { margin-top:14px; text-align:center; font-size:.95rem; min-height:1.2em; }
  .ok { color:#1a9e4b; } .err { color:#d93025; }
</style>
</head>
<body>
<div class="card">
  <h1>ESP32 OTA Updater</h1>
  <table class="info">
)rawliteral";

static const char PAGE_TAIL[] PROGMEM = R"rawliteral(
  </table>
  <div id="drop">.bin-Datei hierher ziehen oder klicken<br><small id="fname"></small></div>
  <input type="file" id="file" accept=".bin" hidden>
  <button id="btn" disabled>Firmware hochladen</button>
  <div class="bar" id="bar"><div id="fill"></div></div>
  <div id="msg"></div>
</div>
<script>
const drop = document.getElementById('drop'), file = document.getElementById('file'),
      btn = document.getElementById('btn'), bar = document.getElementById('bar'),
      fill = document.getElementById('fill'), msg = document.getElementById('msg'),
      fname = document.getElementById('fname');
let selected = null;

function pick(f) {
  if (!f) return;
  selected = f;
  fname.textContent = f.name + " (" + (f.size/1024).toFixed(1) + " KB)";
  btn.disabled = false; msg.textContent = ""; msg.className = "";
}
drop.onclick = () => file.click();
file.onchange = () => pick(file.files[0]);
drop.ondragover = e => { e.preventDefault(); drop.classList.add('over'); };
drop.ondragleave = () => drop.classList.remove('over');
drop.ondrop = e => { e.preventDefault(); drop.classList.remove('over'); pick(e.dataTransfer.files[0]); };

btn.onclick = () => {
  if (!selected) return;
  btn.disabled = true; bar.style.display = "block"; fill.style.width = "0";
  msg.className = ""; msg.textContent = "Lade hoch ...";
  const fd = new FormData();
  fd.append("firmware", selected, selected.name);
  const xhr = new XMLHttpRequest();
  xhr.open("POST", "/update");
  xhr.upload.onprogress = e => {
    if (e.lengthComputable) {
      const p = Math.round(e.loaded / e.total * 100);
      fill.style.width = p + "%"; msg.textContent = "Lade hoch ... " + p + " %";
    }
  };
  xhr.onload = () => {
    if (xhr.status === 200) {
      fill.style.width = "100%";
      msg.className = "ok";
      msg.textContent = "Update erfolgreich! ESP32 startet neu ...";
    } else {
      msg.className = "err";
      msg.textContent = "Fehler: " + (xhr.responseText || xhr.status);
      btn.disabled = false;
    }
  };
  xhr.onerror = () => {
    msg.className = "err"; msg.textContent = "Verbindungsfehler."; btn.disabled = false;
  };
  xhr.send(fd);
};
</script>
</body>
</html>
)rawliteral";

// ---------------------------------------------------------------
//  Hilfsfunktionen
// ---------------------------------------------------------------
static bool isAuthorized() {
#if OTA_AUTH_ENABLED
  return server.authenticate(OTA_USERNAME, OTA_PASSWORD);
#else
  return true;
#endif
}

static String infoRow(const char* k, const String& v) {
  return String("<tr><td>") + k + "</td><td>" + v + "</td></tr>";
}

// ---------------------------------------------------------------
//  Handler
// ---------------------------------------------------------------
void handleRoot() {
  if (!isAuthorized()) return server.requestAuthentication();

  String ip = (WiFi.getMode() == WIFI_AP) ? WiFi.softAPIP().toString()
                                          : WiFi.localIP().toString();
  String html = FPSTR(PAGE_HEAD);
  html += infoRow("Board", BOARD_NAME);
  html += infoRow("Chip", String(ESP.getChipModel()) + " rev " + ESP.getChipRevision());
  html += infoRow("IP-Adresse", ip);
  html += infoRow("Hostname", WIFI_HOSTNAME);
  html += infoRow("Flash", String(ESP.getFlashChipSize() / 1024) + " KB");
  html += infoRow("Max. Firmware-Größe", String(ESP.getFreeSketchSpace() / 1024) + " KB");
  html += infoRow("Freier Heap", String(ESP.getFreeHeap() / 1024) + " KB");
  html += FPSTR(PAGE_TAIL);
  server.send(200, "text/html", html);
}

void handleUpdateDone() {
  if (!uploadAuthorized) {
    server.send(401, "text/plain", "Nicht autorisiert");
    return;
  }
  if (uploadError.length() > 0 || Update.hasError()) {
    String err = uploadError.length() ? uploadError : String(Update.errorString());
    server.send(500, "text/plain", err);
    return;
  }
  if (!uploadDone) {
    server.send(400, "text/plain", "Keine Datei empfangen");
    return;
  }
  server.sendHeader("Connection", "close");
  server.send(200, "text/plain", "OK");
  rebootAt = millis() + REBOOT_DELAY_MS;
}

void handleUpload() {
  HTTPUpload& upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    uploadError = "";
    uploadDone = false;
    firstChunk = true;
    uploadAuthorized = isAuthorized();
    if (!uploadAuthorized) return;

    Serial.printf("Update gestartet: %s\n", upload.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
      uploadError = Update.errorString();
      Update.printError(Serial);
    }

  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!uploadAuthorized || uploadError.length() > 0) return;

    // Erstes Datenpaket: Magic Byte einer ESP32-Firmware prüfen (0xE9)
    if (firstChunk) {
      firstChunk = false;
      if (upload.buf[0] != 0xE9) {
        uploadError = "Keine gueltige ESP32-Firmware (.bin), erstes Byte: 0x" + String(upload.buf[0], HEX);
        Update.abort();
        return;
      }
    }
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      uploadError = Update.errorString();
      Update.printError(Serial);
    }

  } else if (upload.status == UPLOAD_FILE_END) {
    if (!uploadAuthorized || uploadError.length() > 0) return;

    if (Update.end(true)) {
      Serial.printf("Update erfolgreich: %u Bytes\n", upload.totalSize);
      uploadDone = true;
    } else {
      uploadError = Update.errorString();
      Update.printError(Serial);
    }

  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    uploadError = "Upload abgebrochen";
    Serial.println("Update abgebrochen");
  }
}

// ---------------------------------------------------------------
//  WLAN
// ---------------------------------------------------------------
static void startAccessPoint() {
  WiFi.mode(WIFI_AP);
  const char* pw = (strlen(AP_PASSWORD) >= 8) ? AP_PASSWORD : nullptr;
  WiFi.softAP(AP_SSID, pw, AP_CHANNEL);
  Serial.printf("Access Point '%s' aktiv, IP: %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

static bool connectStation() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(WIFI_HOSTNAME);

#if USE_STATIC_IP
  IPAddress ip(STATIC_IP_ADDR), gw(STATIC_GATEWAY), sn(STATIC_SUBNET), dns(STATIC_DNS);
  if (!WiFi.config(ip, gw, sn, dns)) Serial.println("Statische IP konnte nicht gesetzt werden");
#endif

  Serial.printf("Verbinde mit '%s' ", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_CONNECT_TIMEOUT_MS) {
    delay(300);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("Verbunden, IP: %s\n", WiFi.localIP().toString().c_str());
    return true;
  }
  return false;
}

// ---------------------------------------------------------------
//  Arduino
// ---------------------------------------------------------------
void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(200);
  Serial.println("\n=== ESP32 OTA Updater ===");

#if WIFI_AP_ONLY
  startAccessPoint();
#else
  if (!connectStation()) {
  #if WIFI_AP_FALLBACK
    Serial.println("WLAN-Verbindung fehlgeschlagen -> starte Access Point");
    startAccessPoint();
  #else
    Serial.println("WLAN-Verbindung fehlgeschlagen, Neustart ...");
    delay(2000);
    ESP.restart();
  #endif
  }
#endif

  if (MDNS.begin(WIFI_HOSTNAME)) {
    MDNS.addService("http", "tcp", WEB_PORT);
    Serial.printf("mDNS: http://%s.local\n", WIFI_HOSTNAME);
  }

  server.on("/", HTTP_GET, handleRoot);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpload);
  server.onNotFound([]() { server.send(404, "text/plain", "Nicht gefunden"); });
  server.begin();
  Serial.println("Webserver gestartet");
}

void loop() {
  server.handleClient();

  if (rebootAt && millis() > rebootAt) {
    Serial.println("Neustart ...");
    ESP.restart();
  }

#if !WIFI_AP_ONLY
  // Verbindung im Station-Modus bei Abbruch wiederherstellen
  static uint32_t lastCheck = 0;
  if (WiFi.getMode() == WIFI_STA && millis() - lastCheck > 10000) {
    lastCheck = millis();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WLAN verloren, verbinde neu ...");
      WiFi.reconnect();
    }
  }
#endif
}
