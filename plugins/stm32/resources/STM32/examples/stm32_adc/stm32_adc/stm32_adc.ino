#include <Arduino.h>

// Connect the signal being tested to PA0 (ADC input channel 0).
// Keep the input between ground and the board's 3.3 V analog reference.
const uint32_t ADC_PIN = PA0;
const uint16_t ADC_MAX_VALUE = 4095;
const uint16_t ADC_REFERENCE_MV = 3300;
const uint8_t SAMPLE_COUNT = 16;

void setup()
{
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(ADC_PIN, INPUT_ANALOG);

  Serial.println("STM32 ADC test");
  Serial.println("samples,average_raw,millivolts");
}

void loop()
{
  uint32_t sampleTotal = 0;

  for (uint8_t sample = 0; sample < SAMPLE_COUNT; ++sample)
  {
    sampleTotal += analogRead(ADC_PIN);
    delay(2);
  }

  const uint16_t averageRaw = sampleTotal / SAMPLE_COUNT;
  const uint16_t millivolts =
      (static_cast<uint32_t>(averageRaw) * ADC_REFERENCE_MV) / ADC_MAX_VALUE;

  Serial.print(SAMPLE_COUNT);
  Serial.print("    ");
  Serial.print(averageRaw);
  Serial.print("    ");
  Serial.println(millivolts);

  delay(500);
}
