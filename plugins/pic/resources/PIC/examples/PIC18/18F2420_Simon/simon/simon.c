/* Simon, the memory game, for PIC18F2420 (MPLAB XC8)
 *
 * Watch the lights, and repeat them in the same order.
 * After each round the song has one more note.
 *
 * What to learn here:
 *  - Buttons without resistors: PORTB has its own pull-up resistors.
 *  - Two interrupt priorities, the special thing of the PIC18:
 *      high: the sound, it can't wait, or you would hear it.
 *      low:  the clock that counts milliseconds.
 *  - Sound without work: the compare unit (CCP1) changes the pin at the exact time.
 *
 * Compile: xc8-cc -mcpu=18F2420 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O1 -o simon.hex simon.c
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

#define MAX_ROUNDS  99          // The score has 2 digits
#define NOBODY      255

// Half period of each note, in Timer 1 ticks of 0.5 us: 1000000 / frequency
const uint16_t notes[4] = { 2410, 3185, 3968, 4785 };   // 415, 314, 252 and 209 Hz
#define WRONG_NOTE  11905                               // 84 Hz
#define NO_NOTE     0

uint8_t           song[MAX_ROUNDS];     // The song: numbers from 0 to 3
volatile uint16_t halfPeriod;
volatile uint16_t ms;                   // Milliseconds, it goes back to 0 after 65535
uint16_t          randomBits = 1;


//---------- Interrupts ------------------------------------------------

void __interrupt( high_priority ) soundInterrupt( void )
{
    if( PIR1bits.CCP1IF )       // The compare unit has just changed the speaker pin
    {
        PIR1bits.CCP1IF = 0;
        CCPR1 += halfPeriod;    // Next change
    }
}

void __interrupt( low_priority ) clockInterrupt( void )
{
    if( PIR1bits.TMR2IF )       // Every millisecond
    {
        PIR1bits.TMR2IF = 0;
        ms++;
    }
}


//---------- Time ------------------------------------------------------

uint16_t now( void )
{
    uint16_t t;
    INTCONbits.GIEL = 0;        // ms has 2 bytes: it must not change while we read it
    t = ms;
    INTCONbits.GIEL = 1;
    return t;
}

void wait( uint16_t time )
{
    uint16_t start = now();
    while( (uint16_t)(now() - start) < time );
}


//---------- Lights, sound and buttons ---------------------------------

void sound( uint16_t half )
{
    PIE1bits.CCP1IE = 0;
    CCP1CON  = 0;                       // Silence
    LATCbits.LATC2 = 0;
    if( half == NO_NOTE ) return;

    halfPeriod = half;
    CCPR1 = TMR1 + half;
    CCP1CON  = 0b00000010;              // Compare mode: change the pin at each match
    PIR1bits.CCP1IF = 0;
    PIE1bits.CCP1IE = 1;
}

void lights( uint8_t pads ) { LATB = (uint8_t)(pads << 4); }   // Pads 1 to 4: RB4 to RB7

void showScore( uint8_t score )         // 2 displays with decoder: 4 bits for each digit
{
    LATA = (uint8_t)(((score / 10) << 4) | (score % 10));
}

uint8_t readPad( void )                 // Pads 1 to 4: RB3 to RB0. Pressed = 0
{
    if( !PORTBbits.RB3 ) return 0;
    if( !PORTBbits.RB2 ) return 1;
    if( !PORTBbits.RB1 ) return 2;
    if( !PORTBbits.RB0 ) return 3;
    return NOBODY;
}

void playPad( uint8_t pad, uint16_t time )
{
    lights( (uint8_t)(1 << pad) );
    sound( notes[pad] );
    wait( time );
    lights( 0 );
    sound( NO_NOTE );
}

uint8_t waitPad( uint16_t limit )       // Which pad do you press? NOBODY: too late
{
    uint16_t start = now();
    uint8_t  pad;

    while( (pad = readPad()) == NOBODY )
        if( (uint16_t)(now() - start) >= limit ) return NOBODY;

    lights( (uint8_t)(1 << pad) );      // Light and sound while you press it
    sound( notes[pad] );
    wait( 100 );
    while( readPad() == pad );
    lights( 0 );
    sound( NO_NOTE );
    wait( 30 );                         // Real buttons bounce
    return pad;
}

uint8_t randomPad( void )               // Shift register with feedback: 65535 different steps
{
    uint8_t i;
    for( i = 0; i < 7; i++ )
    {
        uint8_t out = randomBits & 1;
        randomBits >>= 1;
        if( out ) randomBits ^= 0xB400;
    }
    return randomBits & 3;
}


//---------- The game --------------------------------------------------

void waitStart( void )                  // The lights run until somebody presses a pad
{
    uint8_t  pad  = 0;
    uint16_t last = now();

    lights( 1 );
    while( readPad() == NOBODY )
    {
        randomBits++;                   // Nobody knows when you will press: a good random number
        if( (uint16_t)(now() - last) >= 250 )
        {
            last = now();
            pad = (pad + 1) & 3;
            lights( (uint8_t)(1 << pad) );
        }
    }
    if( randomBits == 0 ) randomBits = 1;
    lights( 0 );
    while( readPad() != NOBODY );
    wait( 800 );
}

void gameOver( uint8_t pad )            // pad: the one that you had to press
{
    uint8_t i;
    sound( WRONG_NOTE );
    for( i = 0; i < 4; i++ )
    {
        lights( (uint8_t)(1 << pad) );
        wait( 200 );
        lights( 0 );
        wait( 150 );
    }
    sound( NO_NOTE );
    while( readPad() != NOBODY );
}

void play( void )
{
    uint8_t  rounds, i;
    uint16_t time;

    showScore( 0 );
    for( rounds = 1; rounds <= MAX_ROUNDS; rounds++ )
    {
        song[rounds - 1] = randomPad();                         // One more note

        time = rounds <= 5 ? 420 : rounds <= 13 ? 320 : 220;    // Faster and faster
        for( i = 0; i < rounds; i++ )
        {
            playPad( song[i], time );
            wait( 80 );
        }
        for( i = 0; i < rounds; i++ )                           // Your turn
            if( waitPad( 5000 ) != song[i] )
            {
                gameOver( song[i] );
                return;
            }
        showScore( rounds );
        wait( 800 );
    }
}

void main( void )
{
    OSCCON  = 0b01110010;       // Internal clock, 8 MHz: 2 million instructions per second
    ADCON1  = 0b00001111;       // All the pins are digital
    CMCON   = 0b00000111;       // No comparators

    LATA = 0;  TRISA = 0;               // Score
    LATB = 0;  TRISB = 0b00001111;      // RB0 to RB3: buttons. RB4 to RB7: lights
    LATC = 0;  TRISC = 0;               // RC2: speaker
    INTCON2bits.RBPU = 0;               // Pull-up resistors of PORTB

    T1CON = 0b10000001;         // Timer 1: 0.5 us per tick. It gives the time to CCP1

    PR2   = 249;                // Timer 2: 2 MHz / 4 / 250 / 2 = 1000 times per second
    T2CON = 0b00001101;
    PIE1bits.TMR2IE = 1;

    IPR1bits.CCP1IP = 1;        // Sound: high priority
    IPR1bits.TMR2IP = 0;        // Milliseconds: low priority
    RCONbits.IPEN   = 1;
    INTCONbits.GIEH = 1;
    INTCONbits.GIEL = 1;

    while( 1 )
    {
        waitStart();
        play();
    }
}
