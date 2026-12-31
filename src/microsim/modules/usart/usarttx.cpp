/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "usarttx.h"
#include "mcuinterrupts.h"
#include "iopin.h"
#include "simulator.h"

UartTx::UartTx( UsartModule* usart, eMcu* mcu, QString  name )
      : UartTR( usart, mcu, name )
{
    m_period = 0;
}
UartTx::~UartTx( ){}

void UartTx::enable( uint8_t en )
{
    bool enabled = en > 0;
    if( enabled == m_enabled ) return;
    m_enabled = enabled;

    if( enabled ){
        m_state = usartIDLE;
        m_ioPin->setOutState( true );
    }
    else{
        m_state = usartSTOPPED;
        Simulator::self()->cancelEvents( this );
    }
}

void UartTx::runEvent()
{
    if( m_state == usartSTOPPED ) return;
    if( m_state == usartTRANSMIT )
    {
        sendBit();
    }
    else if( m_state == usartTXEND )
    {
        m_state = usartIDLE;
        m_ioPin->setOutState( true );
        m_usart->frameSent( m_data );
}   }

void UartTx::processData( uint8_t data )
{
    m_buffer = data;
    if( m_enabled && m_state == usartIDLE ) startTransmission();
}

void UartTx::startTransmission() // Data loaded to ShiftReg
{
    m_usart->bufferEmpty();
    m_data = m_buffer;

    m_state = usartTRANSMIT;

    uint8_t data = m_data & mDATAMASK;
    m_frame = data<<1;                   // Data + Start bit

    if( mDATABITS == 9 )
    {
        m_bit9  = m_usart->getBit9Tx();
        m_frame |= m_bit9<<9;
    }
    m_framesize = mDATABITS+1;

    if( mPARITY > parNONE )              // Parity bit
    {
        uint16_t parData = data;
        if( mDATABITS == 9 ) parData |= m_bit9<<8;  // Parity covers all data bits
        bool parity = getParity( parData );

        if( parity ) m_frame |= 1<<m_framesize;
        m_framesize++;
    }
    for( int i=0; i<mSTOPBITS; ++i )    // Stop bits
    {
        m_frame |= 1<<m_framesize;
        m_framesize++;
    }
    m_currentBit = 0;
    if( m_period ) sendBit(); // Start transmission

}

void UartTx::sendBit()
{
    m_ioPin->setOutState( m_frame & 1 );
    m_frame >>= 1;

    if( ++m_currentBit == m_framesize ) m_state = usartTXEND; // Data transmission finished

    if( m_period ) Simulator::self()->addEvent( m_period, this ); // Shedule next bit
}

