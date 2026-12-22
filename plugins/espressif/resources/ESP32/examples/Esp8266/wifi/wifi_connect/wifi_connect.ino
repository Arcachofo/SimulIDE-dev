/*
 * ESP8266 Wi-Fi traffic regression: association, DHCP, DNS and TCP TX/RX.
 * Uses the emulated open AP and QEMU user networking.
 * The host running SimulIDE needs Internet access for example.com:80.
 * HOST/PORT/PATH can instead point to a reachable plain HTTP server.
 */

#include <ESP8266WiFi.h>

const char* SSID = "Simu_Wifi";
const char* HOST = "example.com";
const uint16_t PORT = 80;
const char* PATH = "/";

const uint32_t WIFI_TIMEOUT_MS = 20000;
const uint32_t RESPONSE_TIMEOUT_MS = 15000;
const uint32_t TEST_INTERVAL_MS = 10000;
const size_t PREVIEW_BYTES = 512;

unsigned long testNumber = 0;

bool connectWiFi()
{
    Serial.printf("\nConnecting to open AP '%s'", SSID);
    WiFi.begin(SSID);

    uint32_t started = millis();
    while (WiFi.status() != WL_CONNECTED &&
           millis() - started < WIFI_TIMEOUT_MS) {
        Serial.print('.');
        delay(250);
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.printf("\nFAIL: Wi-Fi connection/DHCP timed out (status=%d)\n",
                      int(WiFi.status()));
        return false;
    }

    Serial.println("\nConnected; DHCP configuration:");
    Serial.print("  IP:      "); Serial.println(WiFi.localIP());
    Serial.print("  Gateway: "); Serial.println(WiFi.gatewayIP());
    Serial.print("  Mask:    "); Serial.println(WiFi.subnetMask());
    Serial.print("  DNS:     "); Serial.println(WiFi.dnsIP());
    Serial.print("  MAC:     "); Serial.println(WiFi.macAddress());
    return true;
}

void testTraffic()
{
    Serial.printf("\n--- Traffic test %lu ---\n", ++testNumber);

    IPAddress server;
    Serial.printf("Resolving %s ...\n", HOST);
    if (WiFi.hostByName(HOST, server) != 1) {
        Serial.println("FAIL: DNS resolution failed");
        return;
    }
    Serial.print("DNS OK: "); Serial.println(server);

    WiFiClient client;
    uint32_t started = millis();
    Serial.printf("Connecting TCP port %u ...\n", unsigned(PORT));
    // ESP8266 WiFiClient::connect() has no timeout argument.
    if (!client.connect(server, PORT)) {
        Serial.println("FAIL: TCP connection failed");
        return;
    }
    Serial.printf("TCP connected in %lu ms\n",
                  (unsigned long)(millis() - started));

    String request = String("GET ") + PATH + " HTTP/1.0\r\nHost: " +
                     HOST + ":" + String(PORT) +
                     "\r\nConnection: close\r\n\r\n";
    size_t sent = client.print(request);
    Serial.printf("TX: %u/%u request bytes\n", unsigned(sent),
                  unsigned(request.length()));
    if (sent != request.length()) {
        Serial.println("FAIL: incomplete request write");
        client.stop();
        return;
    }

    size_t received = 0;
    String statusLine;
    bool statusComplete = false;
    started = millis();
    Serial.println("Response preview (up to 512 bytes):");
    while ((client.connected() || client.available()) &&
           millis() - started < RESPONSE_TIMEOUT_MS) {
        int value = client.read();
        if (value < 0) {
            delay(1);
            continue;
        }

        char ch = char(value);
        if (received < PREVIEW_BYTES) Serial.write(uint8_t(ch));
        ++received;
        if (!statusComplete) {
            if (ch == '\n') statusComplete = true;
            else if (ch != '\r' && statusLine.length() < 128) statusLine += ch;
        }
    }

    bool timedOut = millis() - started >= RESPONSE_TIMEOUT_MS;
    client.stop();
    Serial.printf("\nRX: %u response bytes\n", unsigned(received));
    Serial.print("HTTP status: "); Serial.println(statusLine);

    if (received == 0) {
        Serial.println("FAIL: no response bytes received");
    } else if (timedOut) {
        Serial.println("FAIL: response deadline exceeded; RX traffic was received");
    } else if (!statusComplete || !statusLine.startsWith("HTTP/")) {
        Serial.println("FAIL: invalid HTTP response");
    } else {
        int separator = statusLine.indexOf(' ');
        int status = statusLine.substring(separator + 1).toInt();
        if (status >= 200 && status < 300) {
            Serial.println("PASS: DNS, TCP TX/RX and successful HTTP response");
        } else {
            Serial.println("TCP TX/RX OK; HTTP server returned a non-2xx status");
        }
    }
}

void setup()
{
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    Serial.println("\nESP8266 Wi-Fi traffic regression");
}

void loop()
{
    if (WiFi.status() == WL_CONNECTED || connectWiFi()) testTraffic();
    Serial.println("Retrying in 10 seconds ...");
    delay(TEST_INTERVAL_MS);
}
