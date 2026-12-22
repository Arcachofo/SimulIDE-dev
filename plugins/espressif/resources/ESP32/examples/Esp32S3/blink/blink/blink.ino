// GPIO numbers on the ESP32-C3 are not interchangeable with the original
// ESP32. GPIO8 is exposed by the ESP32-C3 package used in this test.
constexpr uint8_t BLINK_PIN = 8;

void setup()
{
  pinMode( BLINK_PIN, OUTPUT );
}

void loop()
{
  digitalWrite( BLINK_PIN, HIGH );
  delay( 500 );
  digitalWrite( BLINK_PIN, LOW );
  delay( 500 );
}
