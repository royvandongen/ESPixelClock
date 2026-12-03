/*
   ESP32 FastLED WebServer: https://github.com/jasoncoon/esp32-fastled-webserver
   Copyright (C) 2017 Jason Coon

   Built upon the amazing FastLED work of Daniel Garcia and Mark Kriegsman:
   https://github.com/FastLED/FastLED

   ESP32 support provided by the hard work of Sam Guyer:
   https://github.com/samguyer/FastLED

   This program is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#define HOSTNAME "ESPixelClock " ///< Hostname. The setup function adds the Chip ID at the end.

const bool apMode = true;

// AP mode password
const char WiFiAPPSK[] = "espixelclock";

#define WIFI_BOOT_WAIT_MS 8000UL   // block this long at boot so the first frame can use NTP
#define WIFI_AP_AFTER_MS  60000UL  // offline this long at runtime: also raise the setup AP
#define WIFI_RETRY_MS     30000UL  // how often to retry the configured network
#define WIFI_AP_HOLD_MS   300000UL // retry at least this often even with a client on the setup AP

static String apName;
static bool apUp = false;

bool wifiConfigured() { return ssid.length() > 0 && ssid != "none"; }

void startSetupAP() {
    IPAddress Ip(192, 168, 1, 1);
    IPAddress NMask(255, 255, 255, 0);
    WiFi.setAutoReconnect(false); // constant scanning makes the AP unusable; wifiTick() retries instead
    WiFi.mode(WIFI_AP_STA);
    bool ok = WiFi.softAP(apName.c_str(), WiFiAPPSK);
    WiFi.softAPConfig(Ip, Ip, NMask);
    apUp = ok;
    Serial.printf("Setup AP %s: %s, http://%s/\n", apName.c_str(), ok ? "up" : "FAILED", WiFi.softAPIP().toString().c_str());
}

void stopSetupAP() {
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    apUp = false;
    Serial.println("Setup AP down");
}

void setupWifi() {
    // Set Hostname.
    String hostname(HOSTNAME);
    uint64_t chipid = ESP.getEfuseMac();
    uint8_t mac = (uint8_t)(chipid>>40);
    hostname += String(mac, HEX); // six octets
    apName = hostname;
    Serial.println("Hostname: " + hostname);

    WiFi.persistent(false);
    WiFi.setHostname(hostname.c_str()); // before mode(), so DHCP sees it
    WiFi.mode(WIFI_STA);

    if (!wifiConfigured()) {
        startSetupAP();
        return;
    }
    WiFi.setAutoReconnect(true);
    Serial.println("Trying SSID " + ssid);
    WiFi.begin(ssid.c_str(), password.c_str());
    uint32_t timer = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - timer < WIFI_BOOT_WAIT_MS) {
        delay(250);
    }
    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("CONNECTED TO: " + ssid + ", IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("Not connected yet; raising setup AP and continuing to retry");
        startSetupAP();
    }
}

// Call from loop(). Never gives up on the configured network.
void wifiTick() {
    static uint32_t offlineSince = 0, lastTry = 0, lastCheck = 0;
    uint32_t ms = millis();
    if (ms - lastCheck < 1000) return;
    lastCheck = ms;

    if (WiFi.status() == WL_CONNECTED) {
        offlineSince = 0;
        if (apUp) stopSetupAP();
        return;
    }
    if (!wifiConfigured()) return;
    if (offlineSince == 0) { offlineSince = ms; lastTry = ms; }
    if (!apUp && ms - offlineSince >= WIFI_AP_AFTER_MS) startSetupAP();
    if (ms - lastTry < WIFI_RETRY_MS) return;
    // someone is using the setup page: leave the radio alone for a while
    if (apUp && WiFi.softAPgetStationNum() > 0 && ms - lastTry < WIFI_AP_HOLD_MS) return;
    lastTry = ms;
    Serial.println("Retrying SSID " + ssid);
    WiFi.disconnect();
    WiFi.begin(ssid.c_str(), password.c_str());
}
