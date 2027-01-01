/* Thermometer with alarm, for PIC18F2520 (MPLAB XC8)
 *
 * The sensor is an NTC: a resistor that goes down when it gets hot.
 * It is 10 k at 25 degrees, and it makes a divider with a resistor of 10 k.
 *
 * What to learn here:
 *  - Read two voltages with the ADC (10 bits: 0 V is 0, 5 V is 1023).
 *  - From voltage to ohms, and from ohms to degrees.
 *  - Draw your own symbols in the LCD.
 *
 * Compile: xc8-cc -mcpu=18F2520 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O1 -o thermometer.hex thermometer.c
 */
#pragma config OSC = INTIO67    // Internal clock: RA6 and RA7 are normal pins
#pragma config MCLRE = OFF      // No reset pin
#pragma config WDT = OFF        // No watchdog
#pragma config LVP = OFF        // RB5 is a normal pin
#pragma config PWRT = ON        // Wait for a good supply at start
#pragma config BOREN = OFF
#pragma config PBADEN = OFF     // PORTB pins are digital

#include <xc.h>
#include <stdint.h>
#include <math.h>

#define _XTAL_FREQ  8000000     // For __delay_ms()

#define SENSOR      0           // AN0 (RA0)
#define ALARM_DIAL  1           // AN1 (RA1)

#define LCD_RS      LATBbits.LATB7
#define LCD_RW      LATBbits.LATB6
#define LCD_EN      LATBbits.LATB5      // Data: RB4 is D4, RB3 is D5, RB2 is D6, RB1 is D7
#define ALARM_LED   LATCbits.LATC7
#define BUZZER      LATCbits.LATC5

// Data of the sensor: see its properties in the circuit
#define R_FIXED     10000.0     // The resistor of the divider
#define R_25        10000.0     // Ohms of the sensor at 25 degrees
#define B_VALUE     3950.0      // How fast it changes


//---------- LCD -------------------------------------------------------

// Our symbols: 5 x 8 dots each
#define THERMOMETER 0
#define BELL        1
#define BAR         1           // BAR + 1 to BAR + 5: columns of the bar

const uint8_t symbols[7][8] = {
    { 0b00100, 0b01010, 0b01010, 0b01110, 0b01110, 0b11111, 0b11111, 0b01110 },
    { 0b00100, 0b01110, 0b01110, 0b01110, 0b11111, 0b00000, 0b00100, 0b00000 },
    { 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b00000 },
    { 0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b00000 },
    { 0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b00000 },
    { 0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b00000 },
    { 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b00000 } };

void lcdNibble( uint8_t n )             // The LCD takes each byte in 2 halves: only 4 wires
{
    LATBbits.LATB4 = (n >> 0) & 1;
    LATBbits.LATB3 = (n >> 1) & 1;
    LATBbits.LATB2 = (n >> 2) & 1;
    LATBbits.LATB1 = (n >> 3) & 1;
    LCD_EN = 1;
    __delay_us( 1 );
    LCD_EN = 0;
}

void lcdByte( uint8_t b, uint8_t isText )
{
    LCD_RS = isText;
    lcdNibble( b >> 4 );
    lcdNibble( b & 15 );
    __delay_us( 50 );
}

void lcdCommand( uint8_t c ) { lcdByte( c, 0 ); }
void lcdChar( char c )       { lcdByte( (uint8_t)c, 1 ); }
void lcdText( const char* t ){ while( *t ) lcdChar( *t++ ); }
void lcdGo( uint8_t line )   { lcdCommand( line == 0 ? 0x80 : 0xC0 ); }

void lcdStart( void )
{
    uint8_t i, j;
    LCD_RW = 0;                         // We only write
    LCD_RS = 0;
    __delay_ms( 50 );
    lcdNibble( 3 ); __delay_ms( 5 );    // The start sequence of its datasheet
    lcdNibble( 3 ); __delay_ms( 1 );
    lcdNibble( 3 ); __delay_ms( 1 );
    lcdNibble( 2 ); __delay_ms( 1 );    // 4 wires
    lcdCommand( 0x28 );                 // 2 lines
    lcdCommand( 0x0C );                 // Display on, no cursor
    lcdCommand( 0x01 );                 // Clear
    __delay_ms( 2 );

    lcdCommand( 0x40 );                 // Send our symbols
    for( i = 0; i < 7; i++ )
        for( j = 0; j < 8; j++ ) lcdChar( (char)symbols[i][j] );
}

void lcdDigit( int16_t n )   { lcdChar( (char)('0' + (uint8_t)(n % 10)) ); }   // The last digit

void lcdTenths( int16_t n )             // 235 is written as " 23.5"
{
    char minus = ' ';
    if( n < 0 ){ minus = '-'; n = -n; }
    if( n >= 1000 )     lcdDigit( n / 1000 );
    else if( n >= 100 ) lcdChar( minus );
    else              { lcdChar( ' ' ); lcdChar( minus ); }
    if( n >= 100 )      lcdDigit( n / 100 );
    lcdDigit( n / 10 );
    lcdChar( '.' );
    lcdDigit( n );
}

void lcdBar( int16_t length, uint8_t cells )    // 5 columns of dots in each cell
{
    uint8_t i;
    for( i = 0; i < cells; i++ )
    {
        if( length >= 5 )     lcdChar( BAR + 5 );
        else if( length > 0 ) lcdChar( (char)(BAR + length) );
        else                  lcdChar( ' ' );
        length -= 5;
    }
}


//---------- Measure ---------------------------------------------------

uint16_t readAdc( uint8_t channel )     // Average of 16: a real sensor has noise
{
    uint8_t  i;
    uint16_t sum = 0;
    ADCON0 = (uint8_t)((channel << 2) | 1);
    for( i = 0; i < 16; i++ )
    {
        ADCON0bits.GO = 1;
        while( ADCON0bits.GO );
        sum += ADRES;
    }
    return sum / 16;
}

int16_t toTenths( uint16_t adc )        // From the ADC to tenths of a degree
{
    double ohms   = R_FIXED * adc / (1023.0 - adc);                         // Divider
    double kelvin = 1.0 / ( log( ohms / R_25 ) / B_VALUE + 1.0 / 298.15 );  // 298.15 K is 25 degrees
    double t = ( kelvin - 273.15 ) * 10;
    return (int16_t)( t < 0 ? t - 0.5 : t + 0.5 );
}


//---------- Main ------------------------------------------------------

void main( void )
{
    uint16_t adc;
    int16_t  celsius, fahrenheit, level;
    uint8_t  alarm = 0, tick = 0;

    OSCCON = 0b01110010;        // Internal clock, 8 MHz
    CMCON  = 0b00000111;        // No comparators
    ADCON1 = 0b00001101;        // AN0 and AN1 are analog, the others digital. From 0 V to 5 V
    ADCON2 = 0b10100001;        // Result at the right, wait 8 us to take the voltage, clock of 1 us

    LATB = 0;  TRISB = 0;       // LCD
    LATC = 0;  TRISC = 0;       // Alarm

    lcdStart();

    while( 1 )                  // 5 times per second
    {
        tick++;
        level = (int16_t)( ( (uint32_t)readAdc( ALARM_DIAL ) * 50 + 511 ) / 1023 );  // 0 to 50 degrees
        adc   = readAdc( SENSOR );

        if( adc < 20 || adc > 1003 )            // Impossible: a broken wire or a short circuit
        {
            lcdGo( 0 ); lcdText( "No sensor!      " );
            lcdGo( 1 ); lcdText( "Check the wires " );
            alarm = 1;
        }
        else
        {
            celsius    = toTenths( adc );
            fahrenheit = (int16_t)( ( (int32_t)celsius * 9 + 2 ) / 5 + 320 );

            if( celsius >= level * 10 )          alarm = 1;
            else if( celsius < level * 10 - 5 )  alarm = 0;     // Half a degree less: it doesn't go on and off all the time

            lcdGo( 0 );
            lcdChar( THERMOMETER );
            lcdTenths( celsius );    lcdText( "\xDF" "C " );    // DF is the small circle
            lcdTenths( fahrenheit ); lcdText( "\xDF" "F" );

            lcdGo( 1 );
            lcdChar( alarm && (tick & 1) ? ' ' : BELL );        // The bell blinks
            if( level >= 10 ) lcdDigit( level / 10 );
            else              lcdChar( ' ' );
            lcdDigit( level );
            lcdText( "\xDF " );
            lcdBar( (celsius + 5) / 10, 11 );                   // One column for each degree
        }
        ALARM_LED = alarm && (tick & 1);
        BUZZER    = alarm && (tick & 1);
        __delay_ms( 200 );
    }
}
