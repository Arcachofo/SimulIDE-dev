/* Space game on a color display, for PIC18F4525 (MPLAB XC8)
 *
 * What to learn here:
 *  - Fast SPI: 8 million bits per second. Even so, to paint the full display takes more than 50 ms,
 *    so the game only paints what changes.
 *  - Sprites: small pictures with a black border. The border cleans the old place. See sprites.h
 *  - A game loop: 40 frames per second, always at the same rhythm, given by Timer 3.
 *  - Only one alien moves in each frame, like in the first space games. When there are few of them,
 *    the turn of each one comes sooner: they get faster, and nobody had to program it!
 *  - Sound in the background, with the interrupt of Timer 0.
 *
 * Compile: xc8-cc -mcpu=18F4525 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O2 -o space_game.hex space_game.c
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
#include "sprites.h"

#define _XTAL_FREQ  32000000    // For __delay_ms()

#define KEY_LEFT    ( !PORTBbits.RB5 )
#define KEY_RIGHT   ( !PORTBbits.RB6 )
#define KEY_FIRE    ( !PORTBbits.RB7 )

#define TFT_DC      LATDbits.LATD4      // 0: command, 1: data
#define TFT_RESET   LATCbits.LATC7
#define TFT_CS      LATCbits.LATC6
#define SPEAKER     LATCbits.LATC2

#define WIDTH       128
#define HEIGHT      160

// Colors: 5 bits of red, 6 of green, 5 of blue
#define BLACK       0x0000
#define WHITE       0xFFFF
#define RED         0xF800
#define ORANGE      0xFC00
#define YELLOW      0xFFE0
#define GREEN       0x07E0
#define CYAN        0x07FF
#define BLUE        0x043F
#define MAGENTA     0xF81F
#define GRAY        0x632C

// The same colors, for the letters of the sprites. The place is the letter & 31: A is 1, B is 2... The dot is 14
uint8_t colorH[32], colorL[32];


//---------- Display ---------------------------------------------------

#define SEND( b )   { SSPBUF = (b); while( !PIR1bits.SSPIF ); PIR1bits.SSPIF = 0; }

void command( uint8_t c )
{
    TFT_DC = 0;
    SEND( c )
    TFT_DC = 1;
}

void window( uint8_t x, uint8_t y, uint8_t w, uint8_t h )   // The next pixels fill this rectangle
{
    command( 0x2A );                    // Columns
    SEND( 0 )  SEND( x )  SEND( 0 )  SEND( x + w - 1 )
    command( 0x2B );                    // Rows
    SEND( 0 )  SEND( y )  SEND( 0 )  SEND( y + h - 1 )
    command( 0x2C );                    // Write
}

void rectangle( uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color )
{
    uint8_t  hi = (uint8_t)(color >> 8), lo = (uint8_t)color;
    uint16_t n = (uint16_t)w * h;
    window( x, y, w, h );
    while( n-- ){ SEND( hi )  SEND( lo ) }
}

void sprite( uint8_t x, uint8_t y, uint8_t w, const char* p )   // All have 8 rows
{
    uint8_t n = w * 8, c;
    window( x, y, w, 8 );
    while( n-- )
    {
        c = *p++ & 31;
        SEND( colorH[c] )
        SEND( colorL[c] )
    }
}

void letter( uint8_t x, uint8_t y, char ch, uint16_t color )    // 6 x 8
{
    uint8_t row, col, bits[6];
    for( col = 0; col < 5; col++ ) bits[col] = font[ch - ' '][col];
    bits[5] = 0;
    window( x, y, 6, 8 );
    for( row = 0; row < 8; row++ )
        for( col = 0; col < 6; col++ )
        {
            if( bits[col] & 1 ){ SEND( (uint8_t)(color >> 8) )  SEND( (uint8_t)color ) }
            else               { SEND( 0 )  SEND( 0 ) }
            bits[col] >>= 1;
        }
}

void text( uint8_t x, uint8_t y, const char* t, uint16_t color )
{
    for( ; *t; t++, x += 6 ) letter( x, y, *t, color );
}

void bigText( uint8_t x, uint8_t y, const char* t, uint16_t color )     // 3 times bigger
{
    uint8_t row, col, bits;
    for( ; *t; t++, x += 18 )
        for( col = 0; col < 5; col++ )
        {
            bits = font[*t - ' '][col];
            for( row = 0; row < 7; row++, bits >>= 1 )
                if( bits & 1 ) rectangle( x + col * 3, y + row * 3, 3, 3, color );
        }
}

void number( uint8_t x, uint8_t y, uint16_t n, uint16_t color )         // 5 digits
{
    uint8_t i;
    for( i = 5; i > 0; i-- )
    {
        letter( x + (i - 1) * 6, y, (char)( '0' + n % 10 ), color );
        n /= 10;
    }
}

void setColor( char c, uint16_t color )
{
    colorH[c & 31] = (uint8_t)(color >> 8);
    colorL[c & 31] = (uint8_t)color;
}

void displayStart( void )
{
    setColor( 'W', WHITE );  setColor( 'R', RED );    setColor( 'O', ORANGE );  setColor( 'Y', YELLOW );
    setColor( 'G', GREEN );  setColor( 'C', CYAN );   setColor( 'B', BLUE );    setColor( 'M', MAGENTA );
    setColor( '.', BLACK );

    SSPSTAT = 0b01000000;               // Data changes when the clock goes down
    SSPCON1 = 0b00100000;               // SPI master, clock = 32 MHz / 4
    PIR1bits.SSPIF = 0;

    TFT_RESET = 0;  __delay_ms( 1 );
    TFT_RESET = 1;  __delay_ms( 120 );
    TFT_CS = 0;
    command( 0x11 );  __delay_ms( 120 );        // Wake up
    command( 0x3A );  SEND( 0x05 )              // 16 bits for each pixel
    command( 0x36 );  SEND( 0x00 )              // Normal position
    rectangle( 0, 0, WIDTH, HEIGHT, BLACK );
    command( 0x29 );                            // Display on
}


//---------- Sound -----------------------------------------------------

volatile uint16_t halfWave;             // Microseconds
volatile uint8_t  noise;
int16_t           soundStep;            // How much halfWave changes in each frame
uint8_t           soundFrames;

void __interrupt() soundInterrupt( void )
{
    static uint8_t r = 1;
    uint16_t t = halfWave;

    if( noise )
    {
        r = (uint8_t)( (r >> 1) ^ ( r & 1 ? 0xB8 : 0 ) );   // Random numbers, from 1 to 255
        t += (uint16_t)r * 8;
    }
    t = 0 - t;
    TMR0H = (uint8_t)(t >> 8);
    TMR0L = (uint8_t)t;
    INTCONbits.TMR0IF = 0;
    SPEAKER = !SPEAKER;
}

void sound( uint16_t half, int16_t step, uint8_t length, uint8_t isNoise )
{
    INTCONbits.TMR0IE = 0;              // The interrupt must not see only half of the change
    halfWave    = half;
    noise       = isNoise;
    soundStep   = step;
    soundFrames = length;
    INTCONbits.TMR0IE = 1;
}

void updateSound( void )
{
    INTCONbits.TMR0IE = 0;
    if( soundFrames == 0 ){ SPEAKER = 0; return; }
    soundFrames--;
    halfWave += (uint16_t)soundStep;
    INTCONbits.TMR0IE = 1;
}


//---------- EEPROM: the best score ------------------------------------

uint8_t eeRead( uint8_t address )
{
    EEADRH = 0;
    EEADR  = address;
    EECON1 = 0b00000001;
    return EEDATA;
}

void eeWrite( uint8_t address, uint8_t data )
{
    EEADRH = 0;
    EEADR  = address;
    EEDATA = data;
    EECON1 = 0b00000100;
    INTCONbits.GIE = 0;
    EECON2 = 0x55;                      // This sequence is the key to write
    EECON2 = 0xAA;
    EECON1bits.WR = 1;
    INTCONbits.GIE = 1;
    while( EECON1bits.WR );
    EECON1 = 0;
}

uint16_t readBest( void )
{
    uint16_t best = ( (uint16_t)eeRead( 0 ) << 8 ) | eeRead( 1 );
    return best == 0xFFFF ? 0 : best;   // New chip
}


//---------- The game --------------------------------------------------

#define COLS        5
#define ROWS        4
#define ALIENS      ( COLS * ROWS )
#define BOMBS       3
#define SHIP_Y      150
#define NOT_USED    0                   // As "y" of a shot, a bomb or an explosion

uint8_t  alienX[ALIENS], alienY[ALIENS], alive[ALIENS];     // The first ones are the lowest row
uint8_t  aliens, turn, legs, goRight, goDown, edge;
uint8_t  shipX, shotX, shotY, bombX[BOMBS], bombY[BOMBS];
uint8_t  boomX, boomY, boomTime;
uint8_t  lives, wave;
uint16_t score, random = 1;

const char* const pictures[ROWS][2] = {
    { octopus1, octopus2 }, { octopus1, octopus2 }, { crab1, crab2 }, { squid1, squid2 } };
const uint8_t points[ROWS] = { 10, 10, 20, 30 };

const uint8_t stars[16][2] = { {5,30},{17,95},{24,61},{33,128},{41,20},{48,104},{55,77},{62,139},
                               {70,45},{79,118},{85,16},{92,88},{101,133},{108,54},{116,107},{123,36} };

uint8_t getRandom( uint8_t n )          // 0 to n-1
{
    random = (random >> 1) ^ ( random & 1 ? 0xB400 : 0 );
    return (uint8_t)( ( (uint16_t)(uint8_t)random * n ) >> 8 );
}

void waitFrame( void )                  // 40 frames per second
{
    while( !PIR2bits.TMR3IF );
    TMR3H = (uint8_t)( (65536 - 25000) >> 8 );      // 25000 us
    TMR3L = (uint8_t)( 65536 - 25000 );
    PIR2bits.TMR3IF = 0;
    updateSound();
}

void pause( uint8_t frames ) { while( frames-- ) waitFrame(); }

void drawAlien( uint8_t i )
{
    sprite( alienX[i], alienY[i], 14, pictures[i / COLS][legs] );
}

void cleanBoom( void )
{
    if( boomY != NOT_USED ) rectangle( boomX, boomY, 14, 8, BLACK );
    boomY = NOT_USED;
}

void drawStar( void )                   // One in each frame: the sprites that pass over them clean them
{
    static uint8_t s = 0;
    uint8_t i, x, y;
    s = (s + 1) & 15;
    x = stars[s][0];
    y = stars[s][1];
    for( i = 0; i < ALIENS; i++ )
        if( alive[i] && (uint8_t)(x - alienX[i]) < 14 && (uint8_t)(y - alienY[i]) < 8 ) return;
    rectangle( x, y, 1, 1, GRAY );
}

void startWave( void )
{
    uint8_t i, top = wave < 5 ? 10 + wave * 6 : 40;     // Each wave starts nearer

    rectangle( 0, 8, WIDTH, HEIGHT - 8, BLACK );
    for( i = 0; i < ALIENS; i++ )
    {
        alienX[i] = 20 + ( i % COLS ) * 18;
        alienY[i] = top + ( ROWS - 1 - i / COLS ) * 12;
        alive[i]  = 1;
    }
    aliens  = ALIENS;
    turn    = 0;
    goRight = 1;
    goDown  = edge = 0;
    shotY   = boomY = NOT_USED;
    for( i = 0; i < BOMBS; i++ ) bombY[i] = NOT_USED;

    text( 46, 90, "WAVE", WHITE );
    letter( 76, 90, (char)( '0' + wave % 10 ), WHITE );
    for( i = 0; i < ALIENS; i++ ){ drawAlien( i ); waitFrame(); }
    pause( 20 );
    rectangle( 46, 90, 36, 8, BLACK );
    sprite( shipX, SHIP_Y, 16, ship );
}

void moveShip( void )
{
    if( KEY_LEFT && shipX > 0 )                   shipX -= 2;
    else if( KEY_RIGHT && shipX < WIDTH - 16 )    shipX += 2;
    else return;
    sprite( shipX, SHIP_Y, 16, ship );
}

uint8_t moveAlien( void )               // Only one. Returns 1 if it arrived at the ground
{
    do{
        turn++;
        if( turn >= ALIENS )            // Everybody moved
        {
            static uint8_t beat = 0;
            turn   = 0;
            legs   = !legs;
            goDown = edge;
            if( edge ) goRight = !goRight;
            edge   = 0;
            beat   = (beat + 1) & 3;
            if( !soundFrames ) sound( 4500 + beat * 600, 0, 3, 0 );     // Their steps
        }
    } while( !alive[turn] );

    if( goDown )
    {
        rectangle( alienX[turn], alienY[turn], 14, 8, BLACK );
        alienY[turn] += 6;
    }
    else if( goRight ) alienX[turn] += 2;
    else               alienX[turn] -= 2;

    if( goRight ? alienX[turn] >= WIDTH - 14 : alienX[turn] < 2 ) edge = 1;     // Everybody goes down in the next turn
    if( goDown ) edge = 0;

    drawAlien( turn );
    return alienY[turn] + 8 >= SHIP_Y;
}

void moveShot( void )
{
    uint8_t i;
    if( shotY == NOT_USED )
    {
        if( !KEY_FIRE ) return;
        shotX = shipX + 7;
        shotY = SHIP_Y - 6;
        rectangle( shotX, shotY, 2, 6, YELLOW );
        sound( 250, 60, 7, 0 );
        return;
    }
    rectangle( shotX, shotY, 2, 6, BLACK );
    shotY -= 5;
    if( shotY < 10 ){ shotY = NOT_USED; return; }

    for( i = 0; i < ALIENS; i++ )
        if( alive[i] && (uint8_t)(shotX - alienX[i] - 1) < 11
            && shotY < alienY[i] + 8 && shotY + 6 > alienY[i] )
        {
            alive[i] = 0;
            aliens--;
            shotY = NOT_USED;
            cleanBoom();
            boomX = alienX[i];
            boomY = alienY[i];
            boomTime = 8;
            sprite( boomX, boomY, 14, explosion );
            sound( 300, 40, 8, 1 );
            score += points[i / COLS];
            number( 36, 0, score, YELLOW );
            return;
        }
    rectangle( shotX, shotY, 2, 6, YELLOW );
}

uint8_t moveBombs( void )               // Returns 1 if one hits the ship
{
    uint8_t i, a, hit = 0;
    for( i = 0; i < BOMBS; i++ )
    {
        if( bombY[i] == NOT_USED )
        {
            if( getRandom( 100 ) > wave ) continue;             // More bombs in each wave
            for( a = getRandom( COLS ); a < ALIENS && !alive[a]; a += COLS );   // The lowest one of a column
            if( a >= ALIENS || alienY[a] > SHIP_Y - 30 ) continue;
            bombX[i] = alienX[a] + 6;
            bombY[i] = alienY[a] + 8;
        }
        else
        {
            rectangle( bombX[i], bombY[i], 2, 2, BLACK );
            bombY[i] += 2;
        }
        if( bombY[i] >= HEIGHT - 6 )
        {
            rectangle( bombX[i], bombY[i], 2, HEIGHT - bombY[i], BLACK );
            bombY[i] = NOT_USED;
            continue;
        }
        rectangle( bombX[i], bombY[i], 2, 6, RED );
        if( bombY[i] + 6 > SHIP_Y + 2 && (uint8_t)(bombX[i] - shipX - 1) < 13 ) hit = 1;
    }
    return hit;
}

void loseLife( void )
{
    uint8_t i;
    lives--;
    letter( 120, 0, (char)( '0' + lives ), YELLOW );
    sprite( shipX, SHIP_Y, 16, brokenShip );
    sound( 800, 60, 40, 1 );
    pause( 50 );
    for( i = 0; i < BOMBS; i++ )
        if( bombY[i] != NOT_USED )
        {
            rectangle( bombX[i], bombY[i], 2, 6, BLACK );
            bombY[i] = NOT_USED;
        }
    if( lives ) sprite( shipX, SHIP_Y, 16, ship );
}

void title( void )
{
    uint8_t  n = 0;
    uint16_t best = readBest();

    rectangle( 0, 0, WIDTH, HEIGHT, BLACK );
    bigText( 20, 10, "SPACE", CYAN );
    bigText( 29, 36, "GAME", MAGENTA );
    sprite( 30, 70, 14, squid1 );    text( 50, 70, "30 POINTS", WHITE );
    sprite( 30, 84, 14, crab1 );     text( 50, 84, "20 POINTS", WHITE );
    sprite( 30, 98, 14, octopus1 );  text( 50, 98, "10 POINTS", WHITE );
    text( 34, 146, "BEST", GREEN );
    number( 64, 146, best, GREEN );

    while( KEY_FIRE ) waitFrame();
    while( !KEY_FIRE )
    {
        waitFrame();
        getRandom( 2 );                 // You don't press the key always at the same time: every game is different
        if( n == 0 )  text( 25, 122, "FIRE TO START", YELLOW );
        if( n == 20 ) text( 25, 122, "             ", YELLOW );
        if( ++n == 30 ) n = 0;
    }
}

void play( void )
{
    uint8_t ground;

    rectangle( 0, 0, WIDTH, HEIGHT, BLACK );
    score = 0;
    lives = 3;
    wave  = 1;
    shipX = 56;
    text( 0, 0, "SCORE", WHITE );
    number( 36, 0, 0, YELLOW );
    text( 84, 0, "LIVES", WHITE );
    letter( 120, 0, '3', YELLOW );
    startWave();

    while( lives )
    {
        waitFrame();
        drawStar();
        moveShip();
        moveShot();
        if( boomY != NOT_USED && --boomTime == 0 ) cleanBoom();

        if( aliens == 0 )
        {
            pause( 30 );
            wave++;
            startWave();
            continue;
        }
        ground = moveAlien();
        if( ground ) lives = 1;         // They are here: the end
        if( moveBombs() || ground ) loseLife();
    }

    rectangle( 20, 66, 88, 30, BLACK );
    text( 37, 70, "GAME OVER", RED );
    if( score > readBest() )
    {
        eeWrite( 0, (uint8_t)(score >> 8) );
        eeWrite( 1, (uint8_t)score );
        text( 28, 84, "NEW RECORD !", GREEN );
    }
    pause( 120 );
}

void main( void )
{
    OSCCON = 0b01110000;        // Internal clock, 8 MHz...
    OSCTUNEbits.PLLEN = 1;      // ...x 4 = 32 MHz: 8 million instructions per second
    CMCON  = 0b00000111;        // No comparators
    ADCON1 = 0b00001111;        // All the pins are digital

    LATC = 0b01000000;          // The display is not selected
    LATD = 0;
    TRISB = 0b11100000;         // RB5 to RB7: buttons
    TRISC = 0;
    TRISD = 0;
    INTCON2bits.RBPU = 0;       // Pull-up resistors for the buttons

    T0CON = 0b10000010;         // Timer 0, sound: 16 bits, 1 MHz
    T3CON = 0b10110001;         // Timer 3, frames: 16 bits, 1 MHz
    INTCONbits.GIE = 1;

    displayStart();
    while( 1 )
    {
        title();
        play();
    }
}
