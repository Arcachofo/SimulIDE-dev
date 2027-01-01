/* 3D solids with colors and light, for PIC18F4620 (MPLAB XC8)
 *
 * What to learn here:
 *  - How to turn a point: two multiplications by a sine, and two by a cosine, for each turn.
 *  - Small numbers: everything is 8 bits. 127 means 1.0, so after each multiplication we divide by 128.
 *  - The PIC18 has a hardware multiplier: the instruction MULWF multiplies 8 x 8 bits without sign.
 *    With sign, the compiler uses it 3 times. It's still much faster than additions.
 *    Push the button to work without it, and look at the time!
 *  - Perspective: what is far is smaller. Also a multiplication.
 *  - Light: a face is bright when its normal looks at the lamp.
 *  - To draw without a copy of the display in RAM (it would be 40 KB): for each row of the display
 *    we only save where each face begins and ends.
 *
 * Compile: xc8-cc -mcpu=18F4620 -mdfp=(folder of the PIC18Fxxxx_DFP pack)/xc8 -O2 -o cube.hex cube.c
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
#include "solids.h"
#include "font.h"

#define _XTAL_FREQ  32000000    // For __delay_ms()

#define KEY_SOLID   ( !PORTBbits.RB7 )  // The button of the joystick
#define KEY_MULT    ( !PORTBbits.RB0 )

#define TFT_DC      LATDbits.LATD4      // 0: command, 1: data
#define TFT_RESET   LATCbits.LATC7
#define TFT_CS      LATCbits.LATC6

#define WIDTH       128
#define HEIGHT      160
#define TOP         14                  // Row 0 of the 3D picture (128 x 128) is here

#define WHITE       0xFFFF
#define YELLOW      0xFFE0
#define GREEN       0x07E0
#define RED         0xF800

typedef struct {
    const char*  name;                  // 12 letters
    const Point* corners;
    const Face*  faces;
    uint8_t      numCorners, numFaces, numColors;
} Solid;

const Solid solids[] = {
    { "CUBE        ", cubeCorners,         cubeFaces,          8,  6, 6 },
    { "PYRAMID     ", pyramidCorners,      pyramidFaces,       5,  5, 5 },
    { "OCTAHEDRON  ", octahedronCorners,   octahedronFaces,    6,  8, 4 },
    { "DODECAHEDRON", dodecahedronCorners, dodecahedronFaces, 20, 12, 6 },
    { "ICOSAHEDRON ", icosahedronCorners,  icosahedronFaces,  12, 20, 1 } };

#define SOLIDS  ( sizeof( solids ) / sizeof( solids[0] ) )

const uint8_t colors[6][3] = {          // Red, green, blue
    {255,190,40}, {70,150,255}, {255,70,60}, {80,220,90}, {190,90,255}, {240,240,240} };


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

void pixels( uint8_t n, uint8_t hi, uint8_t lo )            // n is not 0
{
    do{ SEND( hi )  SEND( lo ) } while( --n );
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
            if( bits[col] & 1 ) pixels( 1, (uint8_t)(color >> 8), (uint8_t)color );
            else                pixels( 1, 0, 0 );
            bits[col] >>= 1;
        }
}

void text( uint8_t x, uint8_t y, const char* t, uint16_t color )
{
    for( ; *t; t++, x += 6 ) letter( x, y, *t, color );
}

void number( uint8_t x, uint8_t y, uint16_t n, uint8_t digits, uint16_t color )
{
    for( x += digits * 6; digits > 0; digits-- )
    {
        x -= 6;
        letter( x, y, (char)( '0' + n % 10 ), color );
        n /= 10;
    }
}

void displayStart( void )
{
    uint8_t y;
    SSPSTAT = 0b01000000;               // Data changes when the clock goes down
    SSPCON1 = 0b00100000;               // SPI master, clock = 32 MHz / 4
    PIR1bits.SSPIF = 0;

    TFT_RESET = 0;  __delay_ms( 1 );
    TFT_RESET = 1;  __delay_ms( 120 );
    TFT_CS = 0;
    command( 0x11 );  __delay_ms( 120 );        // Wake up
    command( 0x3A );  SEND( 0x05 )              // 16 bits for each pixel
    command( 0x36 );  SEND( 0x00 )              // Normal position
    window( 0, 0, WIDTH, HEIGHT );
    for( y = 0; y < HEIGHT; y++ ) pixels( WIDTH, 0, 0 );
    command( 0x29 );                            // Display on
}


//---------- Mathematics -----------------------------------------------

uint8_t hardware = 1;                   // Use the multiplier of the PIC?
int8_t  sine[256];                      // A full turn is 256. 127 is 1.0
int8_t  depth[256];                     // Perspective: how big things are at each distance

int16_t slowMultiply( int8_t a, int8_t b )      // As in the PICs without multiplier: with additions
{
    uint8_t  x = (uint8_t)( a < 0 ? -a : a );
    uint8_t  y = (uint8_t)( b < 0 ? -b : b );
    uint16_t sum = 0, add = x;
    while( y )
    {
        if( y & 1 ) sum += add;
        add <<= 1;
        y >>= 1;
    }
    return ( a < 0 ) != ( b < 0 ) ? -(int16_t)sum : (int16_t)sum;
}

int16_t multiply( int8_t a, int8_t b )
{
    if( hardware ) return (int16_t)a * b;       // With the instruction MULWF
    return slowMultiply( a, b );
}

// ( a * b + c * d ) / 128
int8_t turn( int8_t a, int8_t b, int8_t c, int8_t d )
{
    int16_t sum;
    if( hardware ) sum = (int16_t)a * b + (int16_t)c * d;
    else           sum = slowMultiply( a, b ) + slowMultiply( c, d );

    // To take the high byte is faster than to divide by 128. With 128 more, it goes to the nearest number
    sum = sum * 2 + 128;
    return (int8_t)( sum >> 8 );
}

void startTables( void )
{
    uint16_t i;
    for( i = 0; i < 256; i++ )
    {
        double s = sin( i * ( 2 * 3.14159265 / 256 ) ) * 127;
        sine[i]  = (int8_t)( s < 0 ? s - 0.5 : s + 0.5 );
        depth[i] = (int8_t)( 22400u / ( 528 - i ) );        // i - 128 is z, and our eyes are at 400
    }
}


//---------- 3D --------------------------------------------------------

#define MAX_CORNERS 20
#define MAX_VISIBLE 10

uint8_t px[MAX_CORNERS], py[MAX_CORNERS];       // The corners on the display

// The faces that we see
uint8_t visible;
uint8_t faceTop[MAX_VISIBLE], faceBottom[MAX_VISIBLE], faceHi[MAX_VISIBLE], faceLo[MAX_VISIBLE];
uint8_t left[128][MAX_VISIBLE], right[128][MAX_VISIBLE];    // Where they begin and end in each row

uint8_t boxLeft = 64, boxRight = 65, boxTop = 64, boxBottom = 65;   // The place of the last picture

Point rotate( Point p, uint8_t ax, uint8_t ay )
{
    int8_t sx = sine[ax], cx = sine[(uint8_t)( ax + 64 )];          // The cosine is the sine, a quarter of a turn before
    int8_t sy = sine[ay], cy = sine[(uint8_t)( ay + 64 )];
    Point r;
    int8_t z;
    r.x = turn( p.x, cy,  p.z, sy );            // Turn left or right
    z   = turn( p.z, cy, -p.x, sy );
    r.y = turn( p.y, cx, -z,   sx );            // Turn up or down
    r.z = turn( p.y, sx,  z,   cx );
    return r;
}

Point rotateBack( Point p, uint8_t ax, uint8_t ay )
{
    int8_t sx = sine[ax], cx = sine[(uint8_t)( ax + 64 )];
    int8_t sy = sine[ay], cy = sine[(uint8_t)( ay + 64 )];
    Point r;
    int8_t z;
    r.y = turn(  p.y, cx, p.z, sx );
    z   = turn( -p.y, sx, p.z, cx );
    r.x = turn(  p.x, cy, -z,  sy );
    r.z = turn(  p.x, sy,  z,  cy );
    return r;
}

uint8_t shade( uint8_t color, uint8_t light )
{
    if( hardware ) return (uint8_t)( ( (uint16_t)color * light ) >> 8 );
    return (uint8_t)( slowMultiply( (int8_t)( color >> 1 ), (int8_t)( light >> 1 ) ) >> 6 );
}

void calculate( const Solid* s, uint8_t ax, uint8_t ay )
{
    static const Point lamp = { -66, -76, 78 };     // Up, at the left, and on your side
    uint8_t  i, a, b, c, light, red, green, blue;
    int8_t   k;
    int16_t  bright;
    uint16_t color;
    Point    p, l;

    for( i = 0; i < s->numCorners; i++ )
    {
        p = s->corners[i];
        p = rotate( p, ax, ay );
        k = depth[(uint8_t)( p.z + 128 )];
        px[i] = (uint8_t)( 64 + ( ( multiply( p.x, k ) + 64 ) >> 7 ) );
        py[i] = (uint8_t)( 64 + ( ( multiply( p.y, k ) + 64 ) >> 7 ) );
    }

    // It's faster to turn the lamp back once than to turn all the normals
    p = lamp;
    l = rotateBack( p, ax, ay );

    visible = 0;
    for( i = 0; i < s->numFaces && visible < MAX_VISIBLE; i++ )
    {
        const Face* f = &s->faces[i];
        a = f->corner[0];  b = f->corner[1];  c = f->corner[2];

        // Do we see its corners clockwise? If not, we are looking at it from behind
        if( multiply( (int8_t)( px[b] - px[a] ), (int8_t)( py[c] - py[b] ) )
         <= multiply( (int8_t)( py[b] - py[a] ), (int8_t)( px[c] - px[b] ) ) ) continue;

        bright = multiply( f->normal.x, l.x ) + multiply( f->normal.y, l.y ) + multiply( f->normal.z, l.z );
        bright >>= 7;                                       // -127 to 127: how much the face looks at the lamp
        light = 75;
        if( bright > 0 ) light += (uint8_t)( bright + bright / 3 );

        a = i % s->numColors;
        red   = shade( colors[a][0], light );
        green = shade( colors[a][1], light );
        blue  = shade( colors[a][2], light );
        color = ( (uint16_t)( red & 0xF8 ) << 8 ) | ( (uint16_t)( green & 0xFC ) << 3 ) | ( blue >> 3 );
        faceHi[visible] = (uint8_t)( color >> 8 );
        faceLo[visible] = (uint8_t)color;
        faceTop[visible] = i;                               // Used in findEdges()
        visible++;
    }
}

void findEdges( const Solid* s )        // Fills "left" and "right"
{
    uint8_t  v, i, n, a, b, y0, y1, rows, top, bottom;
    uint8_t* p;
    uint16_t x;                         // 8 bits, and 8 more for the fraction
    int16_t  step;

    for( v = 0; v < visible; v++ )
    {
        const Face* f = &s->faces[faceTop[v]];
        n = f->n;
        top = 255;
        bottom = 0;
        for( i = 0; i < n; i++ )
        {
            a = f->corner[i];
            b = f->corner[i + 1 == n ? 0 : i + 1];
            y0 = py[a];
            y1 = py[b];
            if( y0 < top )    top = y0;
            if( y0 > bottom ) bottom = y0;
            if( y0 == y1 ) continue;

            if( y0 < y1 ) p = &right[y0][v];    // Clockwise: the sides that go down are at the right
            else
            {
                uint8_t t = a;  a = b;  b = t;
                y0 = py[a];
                y1 = py[b];
                p = &left[y0][v];
            }
            rows = y1 - y0;
            step = (int16_t)( (int16_t)( px[b] - px[a] ) * 256 ) / rows;
            x    = ( (uint16_t)px[a] << 8 ) + 128;
            do{
                *p = (uint8_t)( x >> 8 );
                p += MAX_VISIBLE;
                x += (uint16_t)step;
            } while( --rows );
        }
        faceTop[v]    = top;
        faceBottom[v] = bottom;
    }
}

void paint( const Solid* s )
{
    uint8_t i, y, x, l, best, bestLeft, x0 = 255, x1 = 0, y0 = 255, y1 = 0, l0, l1, t0, t1;

    for( i = 0; i < s->numCorners; i++ )        // The place of the new picture
    {
        if( px[i] < x0 ) x0 = px[i];
        if( px[i] > x1 ) x1 = px[i];
        if( py[i] < y0 ) y0 = py[i];
        if( py[i] > y1 ) y1 = py[i];
    }
    l0 = x0 < boxLeft  ? x0 : boxLeft;          // Together with the last one, to clean it
    l1 = x1 > boxRight ? x1 : boxRight;
    t0 = y0 < boxTop   ? y0 : boxTop;
    t1 = y1 > boxBottom ? y1 : boxBottom;
    boxLeft = x0;  boxRight = x1;  boxTop = y0;  boxBottom = y1;

    window( l0, t0 + TOP, l1 - l0, t1 - t0 );
    for( y = t0; y < t1; y++ )
    {
        uint8_t* pl = left[y];
        uint8_t* pr = right[y];
        x = l0;
        while( 1 )                              // The next face at the right of x
        {
            best = 255;
            bestLeft = 255;
            for( i = 0; i < visible; i++ )
            {
                if( y < faceTop[i] || y >= faceBottom[i] ) continue;
                l = pl[i];
                if( l >= x && l < bestLeft && pr[i] > l ){ best = i; bestLeft = l; }
            }
            if( best == 255 ) break;
            if( bestLeft > x ) pixels( bestLeft - x, 0, 0 );
            x = pr[best];
            pixels( x - bestLeft, faceHi[best], faceLo[best] );
        }
        if( l1 > x ) pixels( l1 - x, 0, 0 );
    }
}


//---------- Main ------------------------------------------------------

int8_t readStick( uint8_t channel )     // -128 to 127, and 0 near the middle
{
    int8_t v;
    ADCON0 = (uint8_t)( channel << 2 ) | 1;
    ADCON0bits.GO = 1;
    while( ADCON0bits.GO );
    v = (int8_t)( ADRESH - 128 );
    return v > -10 && v < 10 ? 0 : v;
}

int16_t push( int16_t speed, int16_t stick, int16_t calm )   // The stick pushes the solid. Then it goes back to its calm speed
{
    speed += stick;
    speed += ( calm - speed ) / 16;
    return speed;
}

uint16_t readTime( void )               // 2 us
{
    uint8_t l = TMR0L;                  // Reading TMR0L also saves the high byte
    return ( (uint16_t)TMR0H << 8 ) | l;
}

void waitPicture( void )                // 25 pictures per second, or less if the drawing needs more time
{
    while( !PIR2bits.TMR3IF );
    TMR3H = (uint8_t)( (65536 - 40000) >> 8 );      // 40000 us
    TMR3L = (uint8_t)( 65536 - 40000 );
    PIR2bits.TMR3IF = 0;
}

void showMultiplier( void )
{
    text( 0, 152, "MULTIPLIER", WHITE );
    if( hardware ) text( 66, 152, "ON ", GREEN );
    else           text( 66, 152, "OFF", RED );
}

void main( void )
{
    uint8_t  solid = 0, frame = 0, keySolid = 0, keyMult = 0;
    uint16_t ax = 0xE800, ay = 0x1800, start, mathTime, drawTime;
    int16_t  speedX = 0, speedY = 0;

    OSCCON = 0b01110000;        // Internal clock, 8 MHz...
    OSCTUNEbits.PLLEN = 1;      // ...x 4 = 32 MHz: 8 million instructions per second
    CMCON  = 0b00000111;        // No comparators
    ADCON1 = 0b00001101;        // AN0 and AN1 are analog: the joystick
    ADCON2 = 0b00100010;        // Result at the left, wait 8 us, clock of 1 us

    LATC = 0b01000000;          // The display is not selected
    LATD = 0;
    TRISB = 0b10000001;         // RB0 and RB7: buttons
    TRISC = 0;
    TRISD = 0;
    INTCON2bits.RBPU = 0;       // Pull-up resistors for the buttons
    T0CON = 0b10000011;         // Timer 0, to measure: 16 bits, 2 us
    T3CON = 0b10110001;         // Timer 3, for the rhythm: 16 bits, 1 us

    startTables();
    displayStart();
    text( 0, 0, solids[0].name, YELLOW );
    text( 0, 136, "MATH       US", WHITE );
    text( 0, 144, "DRAW       US", WHITE );
    showMultiplier();

    while( 1 )
    {
        waitPicture();
        speedX = push( speedX, -readStick( 0 ), 160 );      // Up is 0 V
        speedY = push( speedY, readStick( 1 ), 260 );
        ax += (uint16_t)speedX;
        ay += (uint16_t)speedY;

        start = readTime();
        calculate( &solids[solid], (uint8_t)( ax >> 8 ), (uint8_t)( ay >> 8 ) );
        mathTime = ( readTime() - start ) * 2;      // Microseconds

        start = readTime();
        findEdges( &solids[solid] );
        paint( &solids[solid] );
        drawTime = ( readTime() - start ) * 2;

        if( ( ++frame & 7 ) == 0 )              // The numbers, each 8 pictures
        {
            number( 30, 136, mathTime, 5, hardware ? GREEN : RED );
            number( 30, 144, drawTime, 5, WHITE );
        }

        if( KEY_SOLID && !keySolid )
        {
            if( ++solid == SOLIDS ) solid = 0;
            text( 0, 0, solids[solid].name, YELLOW );
        }
        keySolid = KEY_SOLID;

        if( KEY_MULT && !keyMult )
        {
            hardware = !hardware;
            showMultiplier();
        }
        keyMult = KEY_MULT;
    }
}
