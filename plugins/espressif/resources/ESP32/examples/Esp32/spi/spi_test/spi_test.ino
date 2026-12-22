/* The ESP32 has four SPi buses, however as of right now only two of
 * them are available to use, HSPI and VSPI. Simply using the SPI API
 * as illustrated in Arduino examples will use VSPI, leaving HSPI unused.
 *
 * However if we simply initialize two instance of the SPI class for both
 * of these buses both can be used. However when just using these the Arduino
 * way only will actually be outputting at a time.
 *
 * Logic analyzer capture is in the same folder as this example as
 * "multiple_bus_output.png"
 *
 * created 30/04/2018 by Alistair Symonds
 */

#include <SPI.h>

#define VSPI_MISO MISO  // 
#define VSPI_MOSI MOSI  // 23
#define VSPI_SCLK SCK   // 18
#define VSPI_SS   SS    //  5

#define HSPI_MISO 12
#define HSPI_MOSI 13
#define HSPI_SCLK 14
#define HSPI_SS   15


static const int spiClk = 1000000;  // 1 MHz

//uninitialized pointers to SPI objects
SPIClass *vspi = NULL;
SPIClass *hspi = NULL;

void setup() {
  //initialize two instances of the SPIClass attached to VSPI and HSPI respectively
  vspi = new SPIClass( VSPI );
  vspi->begin();
  pinMode( vspi->pinSS(), OUTPUT ); //set up SS pins as outputs as the Arduino API doesn't handle this

  delay(2000);

  hspi = new SPIClass( HSPI );
  hspi->begin();
  pinMode( hspi->pinSS(), OUTPUT );  //HSPI SS
}

void loop()
{
  spiCommand( vspi, 0b01010101 );  // junk data to illustrate usage
  delay(500);
  spiCommand( hspi, 0b11001100 );
  delay(500);
}

void spiCommand(SPIClass *spi, byte data)
{
  //use it as you would the regular arduino SPI API
  spi->beginTransaction( SPISettings(spiClk, MSBFIRST, SPI_MODE0) );
  digitalWrite( spi->pinSS(), LOW );  //pull SS slow to prep other end for transfer
  spi->transfer(data);
  spi->transfer(data+1);
  spi->transfer(data+2);
  digitalWrite( spi->pinSS(), HIGH );  //pull ss high to signify end of data transfer
  spi->endTransaction();
}
