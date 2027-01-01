/* Safe with a secret code, for PIC18F4520 (MPLAB XC8)
 *
 * What to learn here:
 *  - Keypad: 12 keys with only 7 wires. Three columns, four rows.
 *  - Sleep: the PIC sleeps until somebody touches a key (interrupt of RB4 to RB7).
 *  - EEPROM: the code is still there without power.
 *  - A program for security thinks about cheaters. What happens if somebody turns off the power...
 *      ...after a wrong code, to get more tries?   The try is saved BEFORE looking at the code.
 *      ...during the 20 seconds of waiting?        It waits again from the beginning.
 *      ...while the new code is being saved?       It goes to a second place, and one byte says which place is good.
 *
 * Compile: xc8-cc -mcpu=18F4520 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O1 -o safe.hex safe.c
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

#define _XTAL_FREQ  8000000     // For __delay_ms()

#define LCD_EN      LATAbits.LATA4      // Data: RA3 is D4, RA2 is D5, RA1 is D6, RA0 is D7
#define LCD_RW      LATAbits.LATA5
#define LCD_RS      LATEbits.LATE0

#define SERVO       LATCbits.LATC7
#define LED_OPEN    LATCbits.LATC6
#define LED_CLOSED  LATCbits.LATC5
#define BUZZER      LATCbits.LATC4

#define DIGITS      4
#define MAX_TRIES   3
#define WAIT_TIME   20          // Seconds

// EEPROM. A new chip has 0xFF everywhere
#define EE_PLACE    0           // Which code is good: 0, 1, or 0xFF: nobody changed it, it's 1234
#define EE_TRIES    1           // Wrong codes, one after another
#define EE_CODES    4           // Two places of 4 digits


//---------- EEPROM ----------------------------------------------------

uint8_t eeRead( uint8_t address )
{
    EEADR  = address;
    EECON1 = 0b00000001;        // Read
    return EEDATA;
}

void eeWrite( uint8_t address, uint8_t data )
{
    EEADR  = address;
    EEDATA = data;
    EECON1 = 0b00000100;        // Writing allowed
    EECON2 = 0x55;              // This sequence is the key to write
    EECON2 = 0xAA;
    EECON1bits.WR = 1;
    while( EECON1bits.WR );     // About 4 ms
    EECON1 = 0;
}


//---------- LCD -------------------------------------------------------

void lcdNibble( uint8_t n )
{
    LATAbits.LATA3 = (n >> 0) & 1;
    LATAbits.LATA2 = (n >> 1) & 1;
    LATAbits.LATA1 = (n >> 2) & 1;
    LATAbits.LATA0 = (n >> 3) & 1;
    LCD_EN = 1;
    __delay_us( 1 );
    LCD_EN = 0;
}

void lcdByte( uint8_t b, uint8_t isText )
{
    LCD_RS = isText;
    lcdNibble( b >> 4 );
    lcdNibble( b & 15 );
    __delay_us( 40 );
}

void lcdCommand( uint8_t c )  { lcdByte( c, 0 ); }
void lcdChar( char c )        { lcdByte( (uint8_t)c, 1 ); }

void lcdLine( uint8_t line, const char* t )     // 16 letters
{
    lcdCommand( line ? 0xC0 : 0x80 );
    while( *t ) lcdChar( *t++ );
}

void lcdStart( void )
{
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
}


//---------- Buzzer and lock -------------------------------------------

void beep( uint8_t times10ms )
{
    BUZZER = 1;
    while( times10ms-- ) __delay_ms( 10 );
    BUZZER = 0;
}

void moveLock( uint8_t open )           // A servo wants a pulse every 20 ms. Its width is the angle
{
    uint8_t i;
    for( i = 0; i < 30; i++ )
    {
        SERVO = 1;
        if( open ) __delay_us( 1000 );  // 1.0 ms: up
        else       __delay_us( 1500 );  // 1.5 ms: to the right
        SERVO = 0;
        __delay_ms( 18 );
    }
    LED_OPEN   = open;
    LED_CLOSED = !open;
}


//---------- Keypad ----------------------------------------------------
// Rows: RB7, RB6, RB5, RB4, with pull-up resistors. Columns: RB3, RB2, RB1.
// A column is 0, or it's an input. Never 1: two keys at the same time would be a short circuit.

#define ROWS        ( PORTB & 0xF0 )
#define NO_KEY      0xF0
#define ALL_COLUMNS 0b11110001          // TRISB: the three columns are 0

const char    keys[4][3] = { { '1','2','3' }, { '4','5','6' }, { '7','8','9' }, { '*','0','#' } };
const uint8_t columns[3] = { 0b11110111, 0b11111011, 0b11111101 };      // TRISB: only one column is 0

char scan( void )                       // Returns 0 if there is no key
{
    uint8_t c, rows;
    char    key = 0;
    for( c = 0; c < 3; c++ )
    {
        TRISB = columns[c];
        __delay_us( 10 );
        rows = ROWS;
        if( !(rows & 0x80) ) key = keys[0][c];
        if( !(rows & 0x40) ) key = keys[1][c];
        if( !(rows & 0x20) ) key = keys[2][c];
        if( !(rows & 0x10) ) key = keys[3][c];
    }
    TRISB = ALL_COLUMNS;
    __delay_us( 10 );
    return key;
}

char waitKey( void )
{
    char key;

    do{                                 // First, all the keys must be free for 20 ms
        while( ROWS != NO_KEY );
        __delay_ms( 20 );
    } while( ROWS != NO_KEY );

    do{
        (void)PORTB;                    // Remember how the rows are now: a change wakes up the PIC
        NOP();
        INTCONbits.RBIF = 0;
        if( ROWS == NO_KEY ) SLEEP();   // The clock stops here. Nearly no current
        NOP();
        __delay_ms( 20 );               // The contacts of a key bounce a little
        key = scan();
    } while( !key );

    beep( 3 );
    return key;
}


//---------- Code ------------------------------------------------------

uint8_t typed[DIGITS];

uint8_t readCode( void )                // Writes 4 digits into "typed". Returns 0 if somebody pressed *
{
    uint8_t n;
    char key;

    lcdCommand( 0xC0 + 10 );
    for( n = 0; n < DIGITS; n++ ) lcdChar( '_' );

    n = 0;
    while( n < DIGITS )
    {
        key = waitKey();
        if( key == '*' ) return 0;
        if( key == '#' ) continue;
        typed[n] = (uint8_t)( key - '0' );
        lcdCommand( 0xC0 + 10 + n );
        lcdChar( '*' );
        n++;
    }
    return 1;
}

uint8_t codeIsRight( void )
{
    uint8_t i, good, different = 0, place = eeRead( EE_PLACE );

    for( i = 0; i < DIGITS; i++ )       // Always look at the 4 digits: the time must not say which one is wrong
    {
        good = place > 1 ? i + 1 : eeRead( EE_CODES + place * DIGITS + i );
        different |= good ^ typed[i];
    }
    return !different;
}

void saveCode( void )
{
    uint8_t i, place = eeRead( EE_PLACE ) == 0 ? 1 : 0;     // The place that is not in use

    for( i = 0; i < DIGITS; i++ ) eeWrite( EE_CODES + place * DIGITS + i, typed[i] );
    eeWrite( EE_PLACE, place );         // Now, in only one step, the new code is the good one
}

void changeCode( void )
{
    uint8_t i, first[DIGITS], different = 0;

    lcdLine( 1, "New code:       " );
    if( !readCode() ) return;
    for( i = 0; i < DIGITS; i++ ) first[i] = typed[i];

    lcdLine( 1, "Again:          " );
    if( !readCode() ) return;
    for( i = 0; i < DIGITS; i++ ) different |= first[i] ^ typed[i];

    if( different )
    {
        lcdLine( 1, "Not the same!   " );
        beep( 50 );
    }
    else
    {
        saveCode();
        lcdLine( 1, "New code saved  " );
        beep( 10 );
    }
    __delay_ms( 1000 );
}

void waitLocked( void )
{
    uint8_t s;
    lcdLine( 0, "Too many errors " );
    for( s = WAIT_TIME; s > 0; s-- )
    {
        lcdLine( 1, "Wait    seconds " );
        lcdCommand( 0xC0 + 5 );
        lcdChar( s > 9 ? '0' + s / 10 : ' ' );
        lcdChar( '0' + s % 10 );
        __delay_ms( 1000 );
    }
    eeWrite( EE_TRIES, 0 );
}


//---------- Main ------------------------------------------------------

void whenClosed( void )                 // Returns when the code is right
{
    uint8_t tries;
    while( 1 )
    {
        tries = eeRead( EE_TRIES );
        if( tries == 0xFF ) tries = 0;              // New chip
        if( tries >= MAX_TRIES ){ waitLocked(); continue; }

        lcdLine( 0, "  Safe closed   " );
        lcdLine( 1, "    Code:       " );
        if( !readCode() ) continue;

        eeWrite( EE_TRIES, tries + 1 );             // Before looking at the code!
        if( codeIsRight() )
        {
            eeWrite( EE_TRIES, 0 );
            return;
        }
        lcdLine( 1, "  Wrong code!   " );
        beep( 50 );
        __delay_ms( 1000 );
    }
}

void whenOpen( void )                   // Returns when somebody closes the safe
{
    char key;
    while( 1 )
    {
        lcdLine( 0, "   Safe open    " );
        lcdLine( 1, "*close #new code" );
        key = waitKey();
        if( key == '*' ) return;
        if( key == '#' ) changeCode();
    }
}

void main( void )
{
    OSCCON = 0b01110000;        // Internal clock, 8 MHz. SLEEP stops everything
    CMCON  = 0b00000111;        // No comparators
    ADCON1 = 0b00001111;        // All the pins are digital

    LATA = 0;  TRISA = 0b11000000;
    LATE = 0;  TRISE = 0;
    LATC = 0;  TRISC = 0;
    LATD = 0;  TRISD = 0;
    LATB = 0;  TRISB = ALL_COLUMNS;
    INTCON2bits.RBPU = 0;       // Pull-up resistors of PORTB
    INTCONbits.RBIE  = 1;       // A change in RB4 to RB7 wakes up the PIC. GIE is 0: no interrupt function

    lcdStart();
    while( 1 )
    {
        lcdLine( 0, "   Closing...   " );
        lcdLine( 1, "                " );
        moveLock( 0 );
        whenClosed();
        lcdLine( 1, "   Opening...   " );
        moveLock( 1 );
        whenOpen();
    }
}
