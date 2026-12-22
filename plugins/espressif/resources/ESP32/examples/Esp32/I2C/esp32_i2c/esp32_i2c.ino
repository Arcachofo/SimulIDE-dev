

#include <LiquidCrystal_AIP31068_I2C.h>

LiquidCrystal_AIP31068_I2C lcd( 0x3E, 16, 2 );

#define BUTTON 4

void setup()
{
  lcd.init();
  lcd.setCursor(3,0);
  lcd.print("Hello, world!");
  delay( 1000 );
}

void loop() 
{
  if( digitalRead( BUTTON ) == LOW)
  {
    lcd.setCursor(3,0);
    lcd.print("BUTTON Low   ");
  }
  else
  {
    lcd.setCursor(3,0);
    lcd.print("BUTTON High  ");
  }
  delay( 50 );
}
