
constexpr uint8_t BLINK_PIN = 2;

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
