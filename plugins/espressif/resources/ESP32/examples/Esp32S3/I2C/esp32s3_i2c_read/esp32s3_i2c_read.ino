#include <Wire.h>

constexpr uint8_t RAM_ADDRESS = 0x50;
constexpr int SDA_PIN = 8;
constexpr int SCL_PIN = 9;
constexpr uint32_t I2C_FREQUENCY = 100000;

const uint8_t testValues[] = {0x01, 0x02, 0x03, 0x04};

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
  
  // Keep the bus active between setting the RAM address and reading its data.
  if (Wire.endTransmission(false) != 0)
  {
    return false;
  }

  if (Wire.requestFrom(RAM_ADDRESS, static_cast<uint8_t>(1), static_cast<uint8_t>(true)) != 1 || !Wire.available())
  {
    return false;
  }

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
      Serial.printf("Write failed at memory address 0x%04X\n", i);
      passed = false;
    }
    else Serial.printf("Writen 0x%02X at memory address 0x%04X\n", value, i);
  }

  Serial.println("Reading test bytes...");
  for (uint8_t i = 0; i < sizeof(testValues); ++i)
  {
    uint8_t value = 0;
    if (!readRam(i, value))
    {
      Serial.printf("Read failed at memory address 0x%04X\n", i);
      passed = false;
    }
    else
    {
      Serial.printf("[0x%04X] wrote 0x%02X, read 0x%02X: %s\n",
                    i, testValues[i], value,
                    value == testValues[i] ? "PASS" : "FAIL");
      passed &= value == testValues[i];
    }
  }

  Serial.println(passed ? "I2C RAM test PASSED" : "I2C RAM test FAILED");
}

void setup()
{
  Serial.begin(115200);
  Serial.println("I2C test setup() start");

  if (!Wire.begin(SDA_PIN, SCL_PIN, I2C_FREQUENCY))
  {
    Serial.println("I2C initialization failed");
    return;
  }
  delay(100);

  Serial.println("I2C test testRam()");
  testRam();
  Serial.println("I2C test setup() exit");
}

void loop()
{
  
  delay(2000);
}
