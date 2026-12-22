#include <Arduino.h>

// Single-channel ADC read on ESP32-S3 ADC1 channel 0 = GPIO1.
// Connect the signal under test to GPIO1. Keep it between 0 V and the
// full-scale voltage of the selected attenuation. S3 ranges from the
// ESP32-S3 ADC reference: ADC_0db 0-850 mV, ADC_2_5db 0-1100 mV,
// ADC_6db 0-1600 mV. ADC_11db full scale is not in that reference (see
// the SimulIDE model notes).
const uint8_t ADC_PIN = 1;               // GPIO1 = ADC1_CH0 on ESP32-S3
const uint16_t ADC_MAX_VALUE = 4095;     // 12-bit resolution

// Attenuation applied to the pin. Change it to test the attenuation setting.
const adc_attenuation_t ADC_ATTEN = ADC_11db;

void setup()
{
  Serial.begin(115200);
  Serial.println("setup()");

  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_ATTEN);

  Serial.println("ESP32-S3 ADC test (GPIO1, ADC1 CH0)");
  Serial.println("raw");
}

void loop()
{
  const uint16_t raw = analogRead(ADC_PIN);

  Serial.println(raw);

  delay(500);
}
