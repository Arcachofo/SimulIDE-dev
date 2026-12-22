
#define PWMPIN 4
#define LOW_SPEED_PWMPIN 5
#define DUTY_RESOLUTION 13
#define PWM_FREQUENCY 1000

int duty = 0;

void setup()
{
  pinMode(PWMPIN, OUTPUT);
  pinMode(LOW_SPEED_PWMPIN, OUTPUT);
  analogWriteResolution(PWMPIN, DUTY_RESOLUTION);
  analogWrite(PWMPIN, 0); // Allocate this pin's LEDC channel.
  analogWriteFrequency(PWMPIN, PWM_FREQUENCY);

  // Configure GPIO5 as a fixed 50% duty PWM output using the Arduino LEDC API.
  // The ESP32-S3 APB clock cannot generate 1 Hz at 13-bit resolution; use a
  // supported frequency instead.
  analogWrite(LOW_SPEED_PWMPIN, 0); // Allocate this pin's LEDC channel.
  analogWriteFrequency(LOW_SPEED_PWMPIN, PWM_FREQUENCY);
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
