#include <Wire.h>

constexpr uint8_t RAM_ADDRESS = 80;

const uint8_t testValues[] = {0x01, 0x02, 0x03, 0x04};

void printHex(uint16_t value, uint8_t digits)
{
  for (uint8_t i = digits; i > 0; --i)
    if (value < (1U << ((i - 1) * 4))) Serial.print('0');

  Serial.print(value, HEX);
}

bool writeRam(uint16_t address, uint8_t value)
{
  Wire.beginTransmission(RAM_ADDRESS);
  Wire.write(static_cast<uint8_t>(address >> 8));
  Wire.write(static_cast<uint8_t>(address));
  
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readRam(uint16_t address, uint8_t &value)
{
  Wire.beginTransmission(RAM_ADDRESS);
  Wire.write(static_cast<uint8_t>(address >> 8));
  Wire.write(static_cast<uint8_t>(address));
  
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom(RAM_ADDRESS, static_cast<uint8_t>(1)) != 1 || !Wire.available())
    return false;

  value = Wire.read();
  return true;
}

void testRam()
{
  bool passed = true;

  Serial.println("Writing test bytes to I2C RAM at address 80...");
  for (uint8_t i = 0; i < sizeof(testValues); ++i)
  {
    uint8_t value = testValues[i];
    if (!writeRam(i, value))
    {
      Serial.print("Write failed at memory address 0x");
      printHex(i, 4);
      Serial.println();
      passed = false;
    }
    else
    {
      Serial.print("Written 0x");
      printHex(value, 2);
      Serial.print(" at memory address 0x");
      printHex(i, 4);
      Serial.println();
    }
  }
  //delay(2000);
  Serial.println("Reading test bytes...");
  for (uint8_t i = 0; i < sizeof(testValues); ++i)
  {
    uint8_t value = 0;
    if (!readRam(i, value))
    {
      Serial.print("Read failed at memory address 0x");
      printHex(i, 4);
      Serial.println();
      passed = false;
    }
    else
    {
      Serial.print("[0x");
      printHex(i, 4);
      Serial.print("] wrote 0x");
      printHex(testValues[i], 2);
      Serial.print(", read 0x");
      printHex(value, 2);
      Serial.print(": ");
      Serial.println(value == testValues[i] ? "PASS" : "FAIL");
      passed &= value == testValues[i];
    }
  }

  Serial.println(passed ? "I2C RAM test PASSED" : "I2C RAM test FAILED");
}

void setup()
{
  Serial.begin(115200);
  // Use the board's default I2C1 pins (commonly PB7/SDA and PB6/SCL on STM32F100).
  Wire.begin();
  delay(100);

  testRam();
}

void loop()
{
  
  //delay(2000);
}
