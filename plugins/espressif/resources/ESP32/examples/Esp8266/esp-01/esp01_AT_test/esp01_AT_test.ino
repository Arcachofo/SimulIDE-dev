#include <Arduino.h>
#include <string.h>

/*
 * ESP-01 AT firmware smoke test.
 *
 * Compile and run this on a separate Arduino host; do not flash it to the
 * ESP-01. The ESP-01 keeps running its AT firmware, and this sketch sends
 * commands to it over UART0.
 *
 * Arduino Nano wiring (native hardware UART):
 *   D0 / RX <- ESP-01 TX / GPIO1
 *   D1 / TX -> ESP-01 RX / GPIO3
 *   Connect grounds if using real hardware.
 *
 * Serial is dedicated to the ESP-01, so the USB Serial Monitor cannot be used
 * for diagnostics at the same time. The built-in LED stays on when all tests
 * pass and blinks when any test fails.
 */

static const uint32_t ESP01_BAUD = 115200;
static const uint32_t COMMAND_TIMEOUT_MS = 3000;
static const uint32_t RESPONSE_QUIET_MS = 180;
static const size_t RESPONSE_SIZE = 512;
static bool testsComplete = false;
static bool testsPassed = false;

struct AtTest {
    const char* command;
    const char* expected;
};

static const AtTest tests[] = {
    { "AT",             "OK" },
    { "AT+GMR",         "AT version:" },
    { "AT+UART_CUR?",   "+UART_CUR:" },
    { "AT+CWMODE?",     "+CWMODE:" },
};

static bool contains(const char* text, const char* token)
{
    return token && strstr(text, token) != nullptr;
}

static bool runAtCommand(const char* command, const char* expected,
                         uint32_t timeoutMs = COMMAND_TIMEOUT_MS)
{
    char response[RESPONSE_SIZE];
    size_t length = 0;
    uint32_t started;
    uint32_t lastByte;
    bool received = false;

    // Discard any stale bytes so each result belongs to this command.
    while (Serial.available()) Serial.read();

    Serial.print(command);
    Serial.print("\r\n");
    Serial.flush();

    started = millis();
    lastByte = started;
    while (millis() - started < timeoutMs) {
        while (Serial.available()) {
            int value = Serial.read();
            if (value < 0) break;
            if (length + 1 < sizeof(response)) response[length++] = (char)value;
            received = true;
            lastByte = millis();
        }

        if (received && millis() - lastByte >= RESPONSE_QUIET_MS) break;
    }
    response[length] = '\0';

    bool hasOk = contains(response, "OK\r\n") || contains(response, "OK\n");
    bool hasError = contains(response, "ERROR");
    bool hasExpected = expected == nullptr || contains(response, expected);
    bool passed = hasOk && !hasError && hasExpected;

    return passed;
}

static void runStartupTests()
{
    uint8_t passed = 0;
    const uint8_t count = sizeof(tests) / sizeof(tests[0]);

    for (uint8_t i = 0; i < count; ++i) {
        if (runAtCommand(tests[i].command, tests[i].expected)) ++passed;
        delay(300);
    }

    testsPassed = passed == count;
    testsComplete = true;
}

void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);
    Serial.begin(ESP01_BAUD);

    delay(2000);
    runStartupTests();
}

void loop()
{
    if (testsComplete && testsPassed) {
        digitalWrite(LED_BUILTIN, HIGH);
    } else if (testsComplete) {
        digitalWrite(LED_BUILTIN, (millis() / 250) & 1);
    }
}
