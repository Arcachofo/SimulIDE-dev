
#include <LiquidCrystal_AIP31068_I2C.h>


LiquidCrystal_AIP31068_I2C lcd( 0x3E, 16, 2 );



// the setup function runs once when you press reset or power the board
void setup()
{
  pinMode(PB1, OUTPUT);
  pinMode(PB2, OUTPUT);
  pinMode(PA12, OUTPUT);

  Serial.begin(9600);
  Serial.println("Serial test");


  lcd.init();
  lcd.setCursor(3,0);
  lcd.print("Hello, world!");
  delay( 100 );

}

// the loop function runs over and over again forever
void loop()
{
  digitalWrite(PB1, HIGH);   // turn the LED on (HIGH is the voltage level)
  delay( 500 );
  digitalWrite(PB1, LOW);    // turn the LED off by making the voltage LOW
  delay( 500 );
  digitalWrite(PA12, digitalRead( PB3 ) );   

}

