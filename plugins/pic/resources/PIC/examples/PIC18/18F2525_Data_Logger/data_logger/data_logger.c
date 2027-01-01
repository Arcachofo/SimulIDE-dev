/* Data logger, for PIC18F2525 (MPLAB XC8)
 *
 * Saves the temperature and the time in the EEPROM of the PIC,
 * and shows them in the terminal when you ask.
 *
 * What to learn here:
 *  - I2C: the clock (DS1307) and the thermometer (DS1621) share 2 wires.
 *  - Serial port: receive with an interrupt, and send texts.
 *  - EEPROM: 1024 bytes that don't forget when you turn off the supply.
 *  - Idle: the PIC sleeps until the clock or the terminal wake it up.
 *
 * Compile: xc8-cc -mcpu=18F2525 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O1 -o data_logger.hex data_logger.c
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

#define CLOCK           0xD0    // I2C addresses, for writing. To read: address + 1
#define THERMOMETER     0x90
#define LED             LATBbits.LATB6

typedef struct {
    uint8_t day, hour, minute, second;  // As the clock gives them: 0x59 is 59
    int16_t temp;                       // In half degrees: 45 is 22.5
} Record;

#define MAX_RECORDS     170             // 170 x 6 = 1020 bytes of EEPROM
#define PERIOD_ADDRESS  1023            // The last byte: which period
#define EMPTY           0xFF            // An EEPROM without data

const uint8_t periods[4] = { 1, 5, 10, 60 };    // Seconds

uint8_t          count;                 // How many records
uint8_t          period;                // 0 to 3
volatile uint8_t seconds;               // Since the last record
volatile char    key;                   // From the terminal, 0 = nothing


//---------- Interrupts ------------------------------------------------

void __interrupt() interrupts( void )
{
    if( INTCONbits.INT0IF )             // The clock: 1 pulse per second in RB0
    {
        INTCONbits.INT0IF = 0;
        if( seconds < 255 ) seconds++;
    }
    if( PIR1bits.RCIF ) key = (char)RCREG;  // Reading RCREG also clears RCIF
}


//---------- Serial port -----------------------------------------------

void sendChar( char c )
{
    while( !PIR1bits.TXIF );            // Wait until there is space
    TXREG = (uint8_t)c;
}
void sendText( const char* t ) { while( *t ) sendChar( *t++ ); }
void newLine( void )           { sendText( "\r\n" ); }

void sendNumber( uint8_t n )
{
    if( n >= 100 ) sendChar( (char)('0' + n / 100) );
    if( n >= 10 )  sendChar( (char)('0' + n / 10 % 10) );
    sendChar( (char)('0' + n % 10) );
}
void sendBcd( uint8_t b )               // 0x59 is written as 59
{
    sendChar( (char)('0' + (b >> 4)) );
    sendChar( (char)('0' + (b & 15)) );
}
void sendTemp( int16_t t )              // Half degrees: 45 is written as 22.5
{
    char    sign = t < 0 ? '-' : ' ';
    uint8_t n    = (uint8_t)( t < 0 ? -t : t );     // From 0 to 250
    if( n < 20 ) sendChar( ' ' );
    sendChar( sign );
    sendNumber( n / 2 );
    sendText( n & 1 ? ".5" : ".0" );
}


//---------- I2C -------------------------------------------------------

void i2cStart( void )   { SSPCON2bits.SEN  = 1; while( SSPCON2bits.SEN );  }
void i2cRestart( void ) { SSPCON2bits.RSEN = 1; while( SSPCON2bits.RSEN ); }
void i2cStop( void )    { SSPCON2bits.PEN  = 1; while( SSPCON2bits.PEN );  }

uint8_t i2cWrite( uint8_t b )           // Returns 1 if somebody answered
{
    PIR1bits.SSPIF = 0;
    SSPBUF = b;
    while( !PIR1bits.SSPIF );
    return !SSPCON2bits.ACKSTAT;
}

uint8_t i2cRead( uint8_t more )         // more = 0 in the last byte
{
    uint8_t b;
    SSPCON2bits.RCEN = 1;
    while( !SSPSTATbits.BF );           // Wait until the byte is here
    b = SSPBUF;
    SSPCON2bits.ACKDT = !more;
    SSPCON2bits.ACKEN = 1;
    while( SSPCON2bits.ACKEN );
    return b;
}

uint8_t startClock( void )              // 1 pulse per second in the pin SQW
{
    uint8_t ok;
    i2cStart();
    ok = i2cWrite( CLOCK );
    i2cWrite( 7 );                      // Control register
    i2cWrite( 0b00010000 );
    i2cStop();
    return ok;
}

uint8_t startThermometer( void )        // Measure all the time
{
    uint8_t ok;
    i2cStart();
    ok = i2cWrite( THERMOMETER );
    i2cWrite( 0xEE );
    i2cStop();
    return ok;
}

uint8_t measure( Record* r )            // Returns 0 if the thermometer doesn't answer
{
    uint8_t ok;
    i2cStart();
    i2cWrite( CLOCK );
    i2cWrite( 0 );                      // From register 0: second, minute, hour, day of the week, day
    i2cRestart();
    i2cWrite( CLOCK + 1 );
    r->second = i2cRead( 1 ) & 0x7F;
    r->minute = i2cRead( 1 );
    r->hour   = i2cRead( 1 ) & 0x3F;
    i2cRead( 1 );                       // Day of the week, we don't need it
    r->day    = i2cRead( 0 );
    i2cStop();

    i2cStart();
    ok = i2cWrite( THERMOMETER );
    i2cWrite( 0xAA );                   // Read the temperature: degrees, and the half in the highest bit
    i2cRestart();
    i2cWrite( THERMOMETER + 1 );
    r->temp = (int8_t)i2cRead( 1 ) * 2;
    if( i2cRead( 0 ) & 0x80 ) r->temp++;
    i2cStop();
    return ok;
}


//---------- EEPROM ----------------------------------------------------

uint8_t eepromRead( uint16_t address )
{
    EEADRH = (uint8_t)(address >> 8);
    EEADR  = (uint8_t)address;
    EECON1 = 0;
    EECON1bits.RD = 1;
    return EEDATA;
}

void eepromWrite( uint16_t address, uint8_t data )
{
    if( eepromRead( address ) == data ) return;     // It wears out: write only if it's different

    EEDATA = data;
    EECON1bits.WREN = 1;
    INTCONbits.GIE = 0;             // These 3 lines must go together
    EECON2 = 0x55;
    EECON2 = 0xAA;
    EECON1bits.WR = 1;
    INTCONbits.GIE = 1;
    while( EECON1bits.WR );         // 4 ms
    EECON1bits.WREN = 0;
}

void saveRecord( uint8_t n, const Record* r )
{
    const uint8_t* p = (const uint8_t*)r;
    uint8_t i;
    for( i = 0; i < sizeof( Record ); i++ ) eepromWrite( (uint16_t)n * sizeof( Record ) + i, p[i] );
}

void readRecord( uint8_t n, Record* r )
{
    uint8_t* p = (uint8_t*)r;
    uint8_t i;
    for( i = 0; i < sizeof( Record ); i++ ) p[i] = eepromRead( (uint16_t)n * sizeof( Record ) + i );
}


//---------- Commands --------------------------------------------------

void help( void )
{
    sendText( "\r\nDATA LOGGER\r\n"
              "  L  list the saved data\r\n"
              "  P  period\r\n"
              "  C  clear the memory\r\n" );
}

void showPeriod( void )
{
    sendText( "Period: " );
    sendNumber( periods[period] );
    sendText( " s\r\n" );
}

void showRecord( const Record* r )
{
    sendBcd( r->hour );   sendChar( ':' );
    sendBcd( r->minute ); sendChar( ':' );
    sendBcd( r->second );
    sendText( "  " );
    sendTemp( r->temp );
}

void list( void )
{
    Record  r;
    int16_t min = 999, max = -999;
    uint8_t i, bar;

    for( i = 0; i < count; i++ )        // First look for the coldest and the hottest
    {
        readRecord( i, &r );
        if( r.temp < min ) min = r.temp;
        if( r.temp > max ) max = r.temp;
    }
    newLine();
    for( i = 0; i < count; i++ )
    {
        readRecord( i, &r );
        showRecord( &r );
        sendText( " |" );
        bar = max > min ? (uint8_t)( (uint16_t)(r.temp - min) * 30 / (uint16_t)(max - min) ) : 0;
        while( bar-- ) sendChar( '-' );
        sendText( "o\r\n" );
    }
    sendNumber( count );
    sendText( " of " );
    sendNumber( MAX_RECORDS );
    sendText( " saved" );
    if( count )
    {
        sendText( ". Min " );
        sendTemp( min );
        sendText( ", max " );
        sendTemp( max );
    }
    newLine();
}

void clearAll( void )
{
    while( count ) eepromWrite( (uint16_t)(--count) * sizeof( Record ), EMPTY );    // The first byte is enough
    sendText( "Memory is empty\r\n" );
}

void command( char c )
{
    switch( c )
    {
        case 'l': case 'L': list(); break;
        case 'c': case 'C': clearAll(); break;
        case 'p': case 'P':
            period = (period + 1) & 3;
            eepromWrite( PERIOD_ADDRESS, period );
            showPeriod();
            break;
        case '\r': case '\n': break;
        default: help();
    }
}


//---------- Main ------------------------------------------------------

void main( void )
{
    Record r;
    char   c;

    OSCCON = 0b11110010;        // Internal clock, 8 MHz. Bit 7: SLEEP() is Idle, the serial port goes on
    CMCON  = 0b00000111;        // No comparators
    ADCON1 = 0b00001111;        // All the pins are digital

    LATB  = 0;
    TRISB = 0b00000001;         // RB0: pulses of the clock. RB6: LED
    INTCON2bits.RBPU = 0;       // Pull-up resistor in RB0: the clock can only pull down

    SSPADD  = 19;               // I2C: 8 MHz / 4 / 20 = 100 kHz. Pins RC3 and RC4 stay as inputs
    SSPCON1 = 0b00101000;

    TXSTA   = 0b00100100;       // Serial port: 8 MHz / 4 / 52 = 38400 bits per second
    BAUDCON = 0b00001000;
    SPBRGH  = 0;
    SPBRG   = 51;
    RCSTA   = 0b10010000;

    period = eepromRead( PERIOD_ADDRESS );
    if( period > 3 ) period = 0;
    while( count < MAX_RECORDS && eepromRead( (uint16_t)count * sizeof( Record ) ) != EMPTY ) count++;

    help();
    if( !startClock() )       sendText( "The clock doesn't answer!\r\n" );
    if( !startThermometer() ) sendText( "The thermometer doesn't answer!\r\n" );
    showPeriod();

    INTCON2bits.INTEDG0 = 0;    // When the pulse goes down: the clock has just changed the second
    INTCONbits.INT0IF = 0;
    INTCONbits.INT0IE = 1;
    PIE1bits.RCIE     = 1;
    INTCONbits.PEIE   = 1;
    INTCONbits.GIE    = 1;

    while( 1 )
    {
        if( key )
        {
            c = key;
            key = 0;
            command( c );
        }
        if( seconds >= periods[period] )
        {
            seconds = 0;
            if( count < MAX_RECORDS )
            {
                LED = 1;
                if( measure( &r ) )
                {
                    saveRecord( count, &r );
                    count++;
                    showRecord( &r );
                    newLine();
                }
                else sendText( "The thermometer doesn't answer!\r\n" );
                LED = 0;
            }
            else sendText( "Memory is full. L: list, C: clear\r\n" );
        }
        INTCONbits.GIE = 0;                 // Nothing can arrive between the question and SLEEP()
        if( !key && seconds < periods[period] ) SLEEP();    // An interrupt wakes it up, also with GIE = 0
        INTCONbits.GIE = 1;
    }
}
