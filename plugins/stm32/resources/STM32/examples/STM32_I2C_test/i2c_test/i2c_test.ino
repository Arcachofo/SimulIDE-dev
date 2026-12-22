#include <Wire.h>

#define LEDPIN PB1
#define BUTTONPIN PA0
#define SLAVEADDRESS 0x8

int sendData = 0;

void setup()
{
  pinMode( BUTTONPIN, INPUT );
  pinMode( LEDPIN, OUTPUT );
  pinMode( PA12, OUTPUT );
  Wire.begin();
}

void loop()
{
  int buttonValue = digitalRead( BUTTONPIN );

  //Wire.requestFrom(SLAVEADDRESS, 1);
  //byte readData = Wire.read();

  if ( buttonValue ) digitalWrite( LEDPIN, HIGH );
  else               digitalWrite( LEDPIN, LOW );

  if( buttonValue == HIGH ) sendData = 1;
  else                      sendData = 4;

  digitalWrite( PA12, HIGH );
  delay(500);
  
  Wire.beginTransmission( SLAVEADDRESS );
  Wire.write( sendData );
  Wire.endTransmission();

  digitalWrite( PA12, LOW );
  delay(500);
}
