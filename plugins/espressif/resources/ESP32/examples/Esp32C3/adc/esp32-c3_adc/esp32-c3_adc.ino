#include <Arduino.h>

// Single-channel ADC read on ESP32-C3 ADC1 channel 1 = GPIO1.
// ADC1 on ESP32-C3 covers GPIO0..GPIO4 (CH0..CH4). ADC2 (GPIO5) is not
// modelled in SimulIDE and is not used here.
// Connect the signal under test to GPIO1. Keep it between 0 V and the
// full-scale voltage of the selected attenuation. ESP32-C3 measurable ranges
// (datasheet, calibrated): ADC_0db 0-750 mV, ADC_2_5db 0-1050 mV,
// ADC_6db 0-1300 mV, ADC_11db (12 dB) 0-2500 mV.
const uint8_t ADC_PIN = 1;               // GPIO1 = ADC1_CH1 on ESP32-C3
const uint16_t ADC_MAX_VALUE = 4095;     // 12-bit resolution

// Attenuation applied to the pin. Change it to test the attenuation setting.
// ADC_11db is the Arduino-ESP32 name for the 12 dB setting on ESP32-C3.
const adc_attenuation_t ADC_ATTEN = ADC_11db;

void setup()
{
  Serial.begin(115200);
  Serial.println("setup()");

  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_ATTEN);

  Serial.println("ESP32-C3 ADC test (GPIO1, ADC1 CH1)");
  Serial.println("raw");
}

void loop()
{
  const uint16_t raw = analogRead(ADC_PIN);

  Serial.println(raw);

  delay(500);
}
