/* Music box, for PIC18F2620 (MPLAB XC8)
 *
 * A small synthesizer: 6 notes can sound at the same time.
 *
 * What to learn here:
 *  - Sound with PWM: a fast pulse (62500 per second). Its width is the voltage,
 *    and two resistors with two capacitors remove the pulses.
 *  - Draw a wave in RAM, and read it faster or slower: that is the note.
 *  - Multiply in 1 instruction: the PIC18 does it in hardware. Here 94000 times per second.
 *  - Big tables: the songs are in the 64 KB of program memory (see songs.h).
 *
 * Compile: xc8-cc -mcpu=18F2620 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O2 -o music_box.hex music_box.c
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
#include "songs.h"

#define _XTAL_FREQ  32000000    // For __delay_ms()

#define VOICES      6
#define FRAME       125         // Samples in a frame: 15625 / 125 = 125 frames per second, 8 ms each

#define BUTTON      PORTBbits.RB0
#define LCD_RS      LATBbits.LATB7
#define LCD_RW      LATBbits.LATB6
#define LCD_EN      LATBbits.LATB5      // Data: RB4 is D4, RB3 is D5, RB2 is D6, RB1 is D7


//---------- The songs -------------------------------------------------

typedef struct {
    const char* name;           // 16 letters
    const uint8_t (*notes)[2];
    uint16_t tick;              // Milliseconds
} Song;

const Song songs[] = {
    { "   Fur Elise    ", furElise,     160 },
    { "   Canon in D   ", canon,        230 },
    { "  Prelude in C  ", prelude,      190 },
    { " Auld Lang Syne ", auldLangSyne, 270 } };

#define SONGS  ( sizeof( songs ) / sizeof( songs[0] ) )


//---------- Sound -----------------------------------------------------

uint8_t          wave[256];             // One cycle of the sound
uint16_t         phase[VOICES];         // Where each voice is in the wave: the high byte is the position
uint16_t         step[VOICES];          // How much it moves in each sample: the note
uint8_t          volume[VOICES];
int16_t          center;                // Half of all the volumes: the middle of the wave is 128, not 0
volatile uint8_t samples, frames;

uint16_t         loud[VOICES];          // Volume with more precision, for a soft end
uint8_t          note[VOICES];

// The multiplication of 8 x 8 bits takes 1 instruction. We only need the high byte of the result
#define VOICE( v ) \
    phase[v] += step[v]; \
    sum += (uint8_t)( ( (uint16_t)wave[(uint8_t)(phase[v] >> 8)] * volume[v] ) >> 8 );

void __interrupt() sample( void )       // 15625 times per second
{
    static uint16_t duty = 256;         // Calculated the last time, so it always goes out at the exact time
    uint16_t sum = 0;

    PIR1bits.TMR2IF = 0;
    CCPR1L = (uint8_t)(duty >> 2);      // 9 bits: the 7 highest here
    CCP1CONbits.DC1B = (uint8_t)duty & 3;   // and the 2 lowest here

    VOICE( 0 )
    VOICE( 1 )
    VOICE( 2 )
    VOICE( 3 )
    VOICE( 4 )
    VOICE( 5 )

    sum = (uint16_t)( (int16_t)sum - center + 512 );    // 512 is silence
    if( sum & 0x8000 )     sum = 0;     // Too loud: cut it
    else if( sum > 1023 )  sum = 1023;
    duty = sum >> 1;

    if( ++samples == FRAME ){ samples = 0; frames++; }
}

void startSound( void )
{
    uint16_t i;
    for( i = 0; i < 256; i++ )          // The sound of a music box: a note, and a soft one two octaves higher
    {
        double a = i * ( 2 * 3.14159265 / 256 );
        wave[i] = (uint8_t)( 128.5 + 97 * sin( a ) + 29 * sin( 4 * a ) );
    }
    PR2     = 127;                      // PWM: 32 MHz / 4 / 128 = 62500 pulses per second
    CCPR1L  = 64;                       // Half of the time: silence
    CCP1CON = 0b00001100;
    T2CON   = 0b00011100;               // An interrupt every 4 pulses
    PIE1bits.TMR2IE   = 1;
    INTCONbits.PEIE   = 1;
    INTCONbits.GIE    = 1;
}

// Steps of the notes from C7 to B7: frequency * 65536 / 15625. Each octave down is half
const uint16_t steps[12] = { 8779, 9301, 9854, 10440, 11060, 11718, 12415, 13153, 13935, 14764, 15642, 16572 };

void playNote( uint8_t n )
{
    uint8_t  i, v = 0;
    uint16_t s;

    for( i = 0; i < VOICES; i++ )       // Take the voice that has this note, or the softest one
    {
        if( note[i] == n ){ v = i; break; }
        if( loud[i] < loud[v] ) v = i;
    }
    note[v] = n;
    s = steps[n % 12] >> ( 8 - n / 12 );    // C7 is the note 96 = 8 * 12

    PIE1bits.TMR2IE = 0;                // The interrupt must not see only half of the change
    step[v]  = s;
    phase[v] = 0;
    loud[v]  = 0xFF00;
    PIE1bits.TMR2IE = 1;
}

void updateVolumes( void )              // In each frame: all the notes go down slowly
{
    uint8_t i;
    int16_t c = 0;
    for( i = 0; i < VOICES; i++ )
    {
        uint16_t less = ( loud[i] >> ( note[i] >= C6 ? 6 : 7 ) ) + 8;       // High notes are shorter
        loud[i] = loud[i] > less ? loud[i] - less : 0;
        c += (uint8_t)( loud[i] >> 8 );
    }
    PIE1bits.TMR2IE = 0;
    for( i = 0; i < VOICES; i++ ) volume[i] = (uint8_t)( loud[i] >> 8 );
    center = c / 2;
    PIE1bits.TMR2IE = 1;
}


//---------- LCD -------------------------------------------------------

void lcdNibble( uint8_t n )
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
    __delay_us( 40 );
}

void lcdCommand( uint8_t c )  { lcdByte( c, 0 ); }
void lcdChar( uint8_t c )     { lcdByte( c, 1 ); }
void lcdText( const char* t ) { while( *t ) lcdChar( (uint8_t)*t++ ); }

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

    lcdCommand( 0x40 );                 // Our 8 symbols: bars with 1 to 8 lines
    for( i = 0; i < 8; i++ )
        for( j = 0; j < 8; j++ ) lcdChar( j >= 7 - i ? 0x1F : 0 );
}


//---------- Main ------------------------------------------------------

uint8_t bars[16];                       // Low notes at the left, high notes at the right

void showBars( void )
{
    uint8_t i;
    lcdCommand( 0xC0 );
    for( i = 0; i < 16; i++ )
    {
        lcdChar( bars[i] ? bars[i] - 1 : ' ' );
        if( bars[i] ) bars[i]--;
    }
}

uint16_t readCrank( void )              // 0 to 1023. In the middle: normal speed
{
    ADCON0bits.GO = 1;
    while( ADCON0bits.GO );
    return ADRES;
}

void main( void )
{
    uint8_t  song = 0, frame = 0, button = 1, last, n, column;
    uint16_t i = 0;                     // Which note of the song
    uint32_t time = 0, next;            // In 512ths of a frame

    OSCCON = 0b01110000;        // Internal clock, 8 MHz...
    OSCTUNEbits.PLLEN = 1;      // ...x 4 = 32 MHz: 8 million instructions per second
    CMCON  = 0b00000111;        // No comparators
    ADCON1 = 0b00001110;        // Only AN0 is analog: the crank
    ADCON2 = 0b10100010;        // Result at the right, wait 8 us, clock of 1 us
    ADCON0 = 0b00000001;

    LATB = 0;  TRISB = 0b00000001;      // RB0: button. The others: LCD
    LATC = 0;  TRISC = 0;               // RC2: sound
    INTCON2bits.RBPU = 0;               // Pull-up resistor for the button

    lcdStart();
    startSound();
    lcdCommand( 0x80 );
    lcdText( songs[0].name );
    frames = 0;
    next = 125ul * 512 / 2;             // Half a second of silence

    while( 1 )
    {
        while( frame == frames );       // Wait for the next frame
        frame++;

        time += readCrank();
        while( time >= next )           // Time to play the next note, or the next ones
        {
            time -= next;
            n = songs[song].notes[i][0];
            if( n == END )
            {
                song++;
                if( song == SONGS ) song = 0;
                i = 0;
                lcdCommand( 0x80 );
                lcdText( songs[song].name );
                next = 125ul * 512 / 2;
                break;
            }
            playNote( n );
            column = n < C3 ? 0 : ( n - C3 ) / 3;       // A column for every 3 notes
            bars[column > 15 ? 15 : column] = 8;
            next = (uint32_t)songs[song].tick * songs[song].notes[i][1] * 64;   // 1 ms is 512 / 8 = 64
            i++;
        }
        updateVolumes();

        last   = button;
        button = BUTTON;
        if( last && !button )           // Next song. The notes that are still sounding finish alone
        {
            i = 0;
            time = 0;
            song++;
            if( song == SONGS ) song = 0;
            lcdCommand( 0x80 );
            lcdText( songs[song].name );
            next = 125ul * 512 / 2;
        }
        if( (frame & 7) == 0 ) showBars();      // 16 times per second
    }
}
