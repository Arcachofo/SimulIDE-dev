#include <Arduino.h>

static const uint8_t INPUT_PIN  = 4;
static const uint8_t INPUT_GPIO = 4;

static volatile uint32_t edgeCount = 0;
static volatile uint32_t risingCount = 0;
static volatile uint32_t fallingCount = 0;
static volatile uint8_t  lastLevel = 0;

ICACHE_RAM_ATTR void onPinChange()
{
    uint8_t high = (GPIO_REG_READ(GPIO_IN_ADDRESS) & (1UL << INPUT_GPIO)) != 0;

    lastLevel = high;
    if (high) risingCount++;
    else      fallingCount++;
    edgeCount++;

    digitalWrite( 5, high );
}

static const char* levelName(uint8_t level)
{
    return level ? "HIGH" : "LOW";
}

void setup()
{
    Serial.begin(115200);
    delay(200);

    pinMode(5, OUTPUT);
    pinMode(INPUT_PIN, INPUT_PULLUP);
    lastLevel = digitalRead(INPUT_PIN);
    attachInterrupt(digitalPinToInterrupt(INPUT_PIN), onPinChange, CHANGE);

    Serial.println();
    Serial.println("ESP8266 GPIO INPUT/IRQ TEST");
    Serial.println("Pin: D2 / GPIO4, interrupt mode: CHANGE");
    Serial.println("Toggle D2 between LOW and HIGH.");
    Serial.printf("Initial level: %s\n", levelName(lastLevel));
}

void loop()
{
    static uint32_t lastEdges = 0;
    static uint32_t lastReport = 0;

    noInterrupts();
    uint32_t edges = edgeCount;
    uint32_t rising = risingCount;
    uint32_t falling = fallingCount;
    uint8_t level = lastLevel;
    interrupts();

    uint32_t now = millis();

    if (edges != lastEdges) {
        Serial.printf("EDGE total=%lu rising=%lu falling=%lu level=%s\n",
                      (unsigned long)edges,
                      (unsigned long)rising,
                      (unsigned long)falling,
                      levelName(level));
        lastEdges = edges;
        lastReport = now;
    } else if (now - lastReport >= 2000) {
        Serial.printf("HEARTBEAT total=%lu rising=%lu falling=%lu level=%s\n",
                      (unsigned long)edges,
                      (unsigned long)rising,
                      (unsigned long)falling,
                      levelName(level));
        lastReport = now;
    }

    delay(2);
}
