/* Motor: speed and direction, for PIC18F4420 (MPLAB XC8)
 *
 * What to learn here:
 *  - H-bridge: 4 transistors let the current go through the motor in both directions.
 *  - Enhanced PWM (ECCP): the PIC18F4xxx moves the 4 transistors by hardware.
 *    One of the two upper ones is always on, and the lower one of the other side makes the pulses.
 *  - Soft start: the speed changes slowly, and the motor always stops before it turns the other way.
 *  - Emergency stop by hardware (auto-shutdown): the button turns off the bridge,
 *    even if the program is stuck. The program only decides when to start again.
 *
 * Compile: xc8-cc -mcpu=18F4420 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O1 -o motor.hex motor.c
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

#define STOP_BUTTON PORTBbits.RB0   // This pin is also FLT0, the input of the auto-shutdown
#define STOP_LED    LATBbits.LATB7

#define MAX_SPEED   400         // The pulse is always on
#define STEP        4           // Change of speed every 10 ms: from stop to maximum in 1 second
#define CENTER      512         // The dial in the middle: stop
#define DEAD_ZONE   40          // Near the middle is also stop

// CCP1M = 1110: PWM. P1A and P1C are active low (P-channel), P1B and P1D are active high (N-channel)
#define RIGHT       0b01001110  // P1A always on, P1D makes the pulses
#define LEFT        0b11001110  // P1C always on, P1B makes the pulses


int16_t readDial( void )        // -400 (left) to 400 (right)
{
    int16_t v;
    ADCON0bits.GO = 1;
    while( ADCON0bits.GO );
    v = (int16_t)ADRES - CENTER;

    if( v > DEAD_ZONE )       v -= DEAD_ZONE;
    else if( v < -DEAD_ZONE ) v += DEAD_ZONE;
    else return 0;

    v -= v / 8;                 // 470 is a bit more than 400
    if( v >  MAX_SPEED ) v =  MAX_SPEED;
    if( v < -MAX_SPEED ) v = -MAX_SPEED;
    return v;
}

void setSpeed( int16_t speed )
{
    uint16_t duty;

    // The direction only changes here, and the speed was 0 the last time
    if( speed > 0 )      CCP1CON = RIGHT;
    else if( speed < 0 ) CCP1CON = LEFT;

    duty = (uint16_t)( speed < 0 ? -speed : speed );
    CCPR1L = (uint8_t)(duty >> 2);          // The 8 highest bits
    CCP1CONbits.DC1B = (uint8_t)duty & 3;   // The 2 lowest bits
}

void main( void )
{
    int16_t speed = 0, target;

    OSCCON = 0b01110000;        // Internal clock, 8 MHz
    CMCON  = 0b00000111;        // No comparators
    ADCON1 = 0b00001110;        // Only AN0 is analog: the dial
    ADCON2 = 0b10010001;        // Result at the right, wait 4 us, clock of 1 us
    ADCON0 = 0b00000001;

    INTCON2bits.RBPU = 0;       // Pull-up resistor for the button
    LATB  = 0;
    TRISB = 0b00000001;         // RB0: button. RB7: LED

    // First configure the bridge, then connect the pins: no transistor turns on by accident
    PR2      = 99;              // 20 000 pulses per second: people can't hear it
    CCPR1L   = 0;
    CCP1CON  = RIGHT;
    ECCP1AS  = 0b01000100;      // FLT0 low: stop. Then P1A and P1C are 1, P1B and P1D are 0: all off
    T2CON    = 0b00000100;      // Timer 2 on
    TRISCbits.TRISC2 = 0;       // P1A
    TRISD    = 0b00011111;      // P1B, P1C, P1D

    while( 1 )
    {
        target = readDial();

        if( ECCP1ASbits.ECCPASE )           // Somebody pressed STOP. The bridge is already off
        {
            STOP_LED = 1;
            speed = 0;
            if( target == 0 && STOP_BUTTON )    // To start again: dial in the middle
            {
                ECCP1ASbits.ECCPASE = 0;
                STOP_LED = 0;
            }
        }
        else if( speed < target )
        {
            if( speed < 0 && speed > -STEP )      speed = 0;    // Always pass through 0
            else if( target - speed < STEP )      speed = target;
            else                                  speed += STEP;
        }
        else if( speed > target )
        {
            if( speed > 0 && speed < STEP )       speed = 0;
            else if( speed - target < STEP )      speed = target;
            else                                  speed -= STEP;
        }
        setSpeed( speed );
        __delay_ms( 10 );
    }
}
