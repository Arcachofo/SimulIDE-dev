
#define PWMPIN 4
#define LOW_SPEED_PWMPIN 5
#define DUTY_RESOLUTION 13

int duty = 0;

void setup()
{
  pinMode(PWMPIN, OUTPUT);
  pinMode(LOW_SPEED_PWMPIN, OUTPUT);
  analogWriteResolution(PWMPIN, DUTY_RESOLUTION);

  // Configure GPIO5 as a fixed 50% duty, 1 Hz PWM output. Use the Arduino
  // LEDC API rather than ESP32-specific register addresses so the sketch also
  // works with the ESP32-C3 LEDC peripheral.
  analogWrite(LOW_SPEED_PWMPIN, 0); // Allocate this pin's LEDC channel.
  analogWriteFrequency(LOW_SPEED_PWMPIN, 1);
  analogWriteResolution(LOW_SPEED_PWMPIN, DUTY_RESOLUTION);
  analogWrite(LOW_SPEED_PWMPIN, 4096);
}

void loop()
{
  for (int i = 0; i < 256; i++) {
    duty = (i * ((1 << DUTY_RESOLUTION) - 1)) / 255;
    analogWrite(PWMPIN, duty);
    delay(10);
  }
  for (int i = 0; i < 256; i++) {
    duty = ((255 - i) * ((1 << DUTY_RESOLUTION) - 1)) / 255;
    analogWrite(PWMPIN, duty);
    delay(10);
  }
}
