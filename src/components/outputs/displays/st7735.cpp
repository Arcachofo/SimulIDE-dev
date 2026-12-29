/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "st7735.h"
#include "itemlibrary.h"

#define tr(str) simulideTr("St7735",str)

Component* St7735::construct( QString type, QString id )
{ return new St7735( type, id ); }

LibraryItem* St7735::libraryItem()
{
    return new LibraryItem(
        "St7735" ,
        "Displays",
        "st7735.png",
        "St7735",
        St7735::construct );
}

St7735::St7735( QString type, QString id )
      : St77xx( type, id )
{
    m_maxWidth  = 132;
    m_maxHeight = 162;
    setDisplaySize( m_maxWidth, m_maxHeight );
    setScale( 1 );
    addOffsetProps();
}
St7735::~St7735(){}

void St7735::setRamSize( int x, int y ) // Default position of usual panels
{
    m_offsetX = 0;
    m_offsetY = 0;
    if     ( x ==  80 && y == 160 ) { m_offsetX = 24; }
    else if( x == 128 && y == 128 ) { m_offsetX =  2; m_offsetY = 1; }
    updateRam();
}

void St7735::updateRam() // RAM can be configured as 128x160, 132x132 or 132x162
{
    int x = m_width  + m_offsetX*2;
    int y = m_height + m_offsetY*2;

    if( m_offsetX || m_offsetY )
    {
        if     ( x <= 128 && y <= 160 ) { x = 128; y = 160; }
        else if( x <= 132 && y <= 132 ) { x = 132; y = 132; }
        else                            { x = 132; y = 162; }
    }
    TftController::setRamSize( x, y );
}
