/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "avrusart.h"
#include "avrsleep.h"
#include "usarttx.h"
#include "usartrx.h"
#include "e_mcu.h"
#include "iopin.h"
#include "datautils.h"
#include "regwatcher.h"

AvrUsart::AvrUsart( eMcu* mcu,  QString name, int number )
        : McuUsart( mcu, name, number )
{
    m_sleepMode = stopNoClkIO;
    m_sender->setSleepMode( stopNoClkIO );
    m_receiver->setSleepMode( stopNoClkIO );
}
AvrUsart::~AvrUsart(){}

void AvrUsart::setup()
{
    m_receiver->setHoldFrame( true ); // Third frame waits in Shift Register

    QString n = m_name.right(1);
    bool ok = false;
    n.toInt( &ok );
    if( !ok ) n = "";
    m_UCSRnA = m_mcu->getReg( "UCSR"+n+"A" );
    //m_UCSRnB = m_mcu->getReg( "UCSR"+n+"B" );
    m_u2xn   = getRegBits( "U2X"+n, m_mcu );

    m_bit9Tx = getRegBits( "TXB8"+n, m_mcu );
    m_bit9Rx = getRegBits( "RXB8"+n, m_mcu );

    m_txEn = getRegBits( "TXEN"+n, m_mcu );
    m_rxEn = getRegBits( "RXEN"+n, m_mcu );

    if( n == "" ) m_modeRB = getRegBits( "UMSEL", m_mcu ); // atmega8
    else          m_modeRB = getRegBits( "UMSEL"+n+"0,UMSEL"+n+"1", m_mcu );

    m_pariRB = getRegBits( "UPM"+n+"0,UPM"+n+"1", m_mcu );
    m_stopRB = getRegBits( "USBS"+n, m_mcu );
    m_UCSZ01 = getRegBits( "UCSZ"+n+"0,UCSZ"+n+"1", m_mcu );
    m_UCSZ2  = getRegBits( "UCSZ"+n+"2", m_mcu );

    m_UBRRnL = m_mcu->getReg( "UBRR"+n+"L" );
    watchRegNames( "UBRR"+n+"L", R_WRITE, this, &AvrUsart::setUBRRnL, m_mcu );

    if( m_mcu->regExist("UBRR"+n+"H") )
    {
        m_UBRRnH = m_mcu->getReg("UBRR"+n+"H");
        watchRegNames( "UBRR"+n+"H", R_WRITE, this, &AvrUsart::setUBRRnH, m_mcu );
    }
    else m_UBRRnH = NULL; // atmega8

    m_UDRIE = getRegBits( "UDRIE"+n, m_mcu );
    m_UDRE  = getRegBits( "UDRE"+n, m_mcu );
    m_TXC   = getRegBits( "TXC"+n, m_mcu );
    m_RXC   = getRegBits( "RXC"+n, m_mcu );
    m_FE    = getRegBits( "FE"+n, m_mcu );
    m_DOR   = getRegBits( "DOR"+n, m_mcu );
    m_MPCM  = getRegBits( "MPCM"+n, m_mcu );

    if( n == "" ) m_UPE = getRegBits( "PE", m_mcu );
    else          m_UPE = getRegBits( "UPE"+n, m_mcu );
}

void AvrUsart::sleep( int mode )
{
    McuUsart::sleep( mode );
    m_sender->sleep( mode );
    m_receiver->sleep( mode );

    if( m_sleeping ){
        m_sender->pauseEvents();
        m_receiver->pauseEvents();
    }else{
        m_sender->resumeEvents();
        m_receiver->resumeEvents();
    }
}

void AvrUsart::configureA( uint8_t newUCSRnA )
{
    bool mpcm = getRegBitsBool( newUCSRnA, m_MPCM );
    m_receiver->ignoreData( mpcm );

    bool speedx2 = getRegBitsBool( newUCSRnA, m_u2xn ); // Double Speed?
    if( speedx2 == m_speedx2 ) return;
    m_speedx2 = speedx2;
    setBaurrate();
}

void AvrUsart::configureB( uint8_t newUCSRnB ) // UCSRnB changed
{
    m_ucsz2 =  getRegBitsVal( newUCSRnB, m_UCSZ2 ) <<2;
    updtDataBits();

    uint8_t txEn = getRegBitsVal( newUCSRnB, m_txEn );
    if( txEn != m_sender->isEnabled() )
    {
        if( txEn ){
            m_sender->getPin()->controlPin( true, true );
            m_sender->getPin()->setPinMode( output );
        }
        else m_sender->getPin()->controlPin( false, false );
        m_sender->enable( txEn );
    }

    uint8_t rxEn = getRegBitsVal( newUCSRnB, m_rxEn );
    if( rxEn != m_receiver->isEnabled() )
    {
        if( rxEn )
        {
            m_receiver->getPin()->controlPin( true, true );
            m_receiver->getPin()->setPinMode( input );
        }
        else m_receiver->getPin()->controlPin( false, false );
        m_receiver->enable( rxEn );
    }
    if( getRegBitsBool( newUCSRnB, m_UDRIE ) ) // Buffer empty Interrupt enabled?
    {
        if( getRegBitsBool( *m_UCSRnA, m_UDRE ) )  // Buffer is empty?
            bufferEmpty();                         // Trigger Buffer empty Interrupt
    }
}

void AvrUsart::configureC( uint8_t newUCSRnC ) // UCSRnC changed
{
    if( !m_UBRRnH && !(newUCSRnC & (1<<7)) ) // atmega8 Writting to UBBRH
    {
        setUBRRnH( newUCSRnC & 0x0F );
        return;
    }
    // clockPol = getRegBitsVal( val, UCPOLn );

    m_mode     = getRegBitsVal( newUCSRnC, m_modeRB );    // UMSELn1, UMSELn0
    m_stopBits = getRegBitsVal( newUCSRnC, m_stopRB )+1;  // UPMn1, UPMno
    m_ucsz01   = getRegBitsVal( newUCSRnC, m_UCSZ01 );
    updtDataBits();

    uint8_t par = getRegBitsVal( newUCSRnC, m_pariRB );
    if( par >= 2 ) m_parity = (parity_t)(par);
    else           m_parity = parNONE;

    /*if( sm0 )  // modes 2 and 3
    {
        if( !sm0 ) // Mode 2
        {
            /// setPeriod(  m_mcu->psInst() );// Fixed baudrate 32 or 64
        }
    }*/
}

void AvrUsart::updtDataBits()
{
    uint8_t ucsz = m_ucsz2 | m_ucsz01;

    if     ( ucsz < 4  ) setDataBits( ucsz+5 ); // 5, 6, 7, 8 bits
    else if( ucsz == 7 ) setDataBits( 9 );
    else                 setDataBits( 8 );      // Reserved values
}

void AvrUsart::setUBRRnL( uint8_t v )
{
    if( *m_UBRRnL == v ) return;
    *m_UBRRnL = v;
    setBaurrate();
}

void AvrUsart::setUBRRnH( uint8_t v )
{
    if( m_UBRRHval == v ) return;
    m_UBRRHval = v;
    setBaurrate();
}

void AvrUsart::setBaurrate( uint8_t )
{
    uint16_t ubrr = *m_UBRRnL | (m_UBRRHval & 0x0F)<<8 ;

    uint64_t period = 16*(ubrr+1)*m_mcu->psInst();
    if( m_speedx2 ) period /= 2;

    setPeriod( period );
}

void AvrUsart::sendByte(  uint8_t data ) // Buffer is being written
{
    if( !m_sender->isEnabled() ) return;

    if( getRegBitsBool( *m_UCSRnA, m_UDRE ) )  // Buffer is empty?
    {
        m_interrupt->clearFlag();//clearRegBits( m_UDRE ); // Transmit buffer now full: Clear UDREn bit
        m_sender->processData( data );
}   }

void AvrUsart::frameSent( uint8_t data )
{
    printOut( data );

    if( getRegBitsBool( *m_UCSRnA, m_UDRE ) ) // Frame sent & Buffer is empty
        m_sender->raiseInt();                 // Raise USART Transmit Complete
    else
        m_sender->startTransmission();        // Buffer contains data, send it
}

void AvrUsart::setRxFlags( uint16_t frame )
{
    if( dataBits() == 9 ) setBit9Rx( ( frame & (1<<8) ) ? 1 : 0 );

    writeRegBits( m_FE, frame & frameError );   // frameError
    writeRegBits( m_DOR, frame & dataOverrun ); // overrun error
    writeRegBits( m_UPE, frame & parityError ); // parityError
}
