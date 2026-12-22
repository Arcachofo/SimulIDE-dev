#include <Arduino.h>

// Single-channel ADC read on ESP32 (classic) ADC1 channel 0 = GPIO36 (VP).
// Connect the signal under test to GPIO36. Keep it between 0 V and the
// full-scale voltage of the selected attenuation (about 0.95 V at ADC_0db,
// 1.25 V at ADC_2_5db, 1.75 V at ADC_6db, 2.45 V at ADC_11db).
const uint8_t ADC_PIN = 36;
const uint16_t ADC_MAX_VALUE = 4095;   // 12-bit default resolution

// Attenuation applied to the pin. Change it to test the attenuation setting.
const adc_attenuation_t ADC_ATTEN = ADC_11db;

void setup()
{
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_ATTEN);

  Serial.println("ESP32 ADC test (GPIO36, ADC1 CH0)");
  Serial.println("raw");
}

void loop()
{
  const uint16_t raw = analogRead(ADC_PIN);

  Serial.println(raw);

  delay(500);
}
