#include <SPI.h>

// ESP32-S3 pin mapping: SCK=GPIO4, MISO=GPIO5, MOSI=GPIO6, CS=GPIO7.
// These GPIOs are routed to the default SPI controller through the GPIO matrix.
static constexpr int SPI_SCK_PIN = 4;
static constexpr int SPI_MISO_PIN = 5;
static constexpr int SPI_MOSI_PIN = 6;
static constexpr int SPI_SS_PIN = 7;

static const int spiClk = 1000000;  // 1 MHz

void setup()
{
  SPI.begin(SPI_SCK_PIN, SPI_MISO_PIN, SPI_MOSI_PIN, SPI_SS_PIN);
  pinMode(SPI_SS_PIN, OUTPUT);
  digitalWrite(SPI_SS_PIN, HIGH);
}

void loop()
{
  spiCommand(0b01010101);
  delay(500);
  spiCommand(0b11001100);
  delay(500);
}

void spiCommand(byte data)
{
  SPI.beginTransaction(SPISettings(spiClk, MSBFIRST, SPI_MODE0));
  digitalWrite(SPI_SS_PIN, LOW);
  SPI.transfer(data);
  SPI.transfer(data + 1);
  SPI.transfer(data + 2);
  digitalWrite(SPI_SS_PIN, HIGH);
  SPI.endTransaction();
}
