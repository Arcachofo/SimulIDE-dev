/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "usartrx.h"
#include "mcuinterrupts.h"
#include "iopin.h"
#include "simulator.h"
#include "connector.h"

UartRx::UartRx( UsartModule* usart, eMcu* mcu, QString name )
      : UartTR( usart, mcu, name )
{
    m_period = 0;
    m_fifoSize = 2;
    m_ignoreData = false;
    m_holdFrame = false;
    m_frameHeld = false;
    m_frameLost = false;
    m_heldFrame = 0;
}
UartRx::~UartRx( ){}

void UartRx::enable( uint8_t en )
{
    bool enabled = en > 0;
    if( enabled == m_enabled ) return;
    m_enabled = enabled;

    if( enabled )  // Start reading
    {
        m_state = usartIDLE;
        m_framesize = 1+mDATABITS+(mPARITY > parNONE ? 1 : 0)+mSTOPBITS;
        m_currentBit = 0;
        m_fifoP = -1;
        m_frameHeld = false;
        m_frameLost = false;
        m_startHigh = m_ioPin->getInpState();
    }else{
        m_state = usartSTOPPED;
        Simulator::self()->cancelEvents( this );
    }

    if( m_interrupt && m_fifoSize > 1 ) m_interrupt->exitCallBack( this, enabled );

    m_ioPin->changeCallBack( this, enabled );  // Wait for start bit if enabled
    m_frame = 0;
}

void UartRx::voltChanged()
{
    if( !m_enabled || m_sleeping ) return;

    bool bit = m_ioPin->getInpState();

    if     ( !m_startHigh &&  bit ) m_startHigh = true;
    else if(  m_startHigh && !bit )                     // Start bit detected
    {
        m_state = usartRECEIVE;
        m_ioPin->changeCallBack( this, false );
        if( m_period ) Simulator::self()->addEvent( m_period/2, this ); // Shedule reception
    }
}

void UartRx::runEvent()
{
    if( m_state == usartRECEIVE ) readBit();
}

void UartRx::readBit()
{
    bool bit = m_ioPin->getInpState();

    if( bit ){
        if( m_currentBit == 0 ){ rxEnd(); return; } // Start bit error
        m_frame += 1<<m_currentBit;                 // Get bit into frame
    }
    else if( m_currentBit == 0 && m_frameHeld )     // Valid Start bit: frame waiting in Shift Register is lost
    {
        m_frameHeld = false;
        m_frameLost = true;
    }
    if( ++m_currentBit == m_framesize )
    {
        m_frame >>= 1;           // Remove Start bit
        byteReceived( m_frame );
        rxEnd();
    }
    else if( m_period ) Simulator::self()->addEvent( m_period, this );
}

void UartRx::rxEnd()
{
    m_currentBit = 0;
    m_frame = 0;

    m_state = usartIDLE;
    m_ioPin->changeCallBack( this, true ); // Wait for next start bit

    if( m_period ) Simulator::self()->cancelEvents( this );
}

void UartRx::byteReceived( uint16_t frame )
{
    if( mDATABITS == 9 && m_ignoreData && (frame & 1<<8) == 0 ) return; // Multi-proccesor data frame

    bool fifoFull = m_fifoP == m_fifoSize-1;

    if( m_holdFrame )
    {
        if( m_frameLost ) frame |= dataOverrun;         // Frames lost before this one
        m_frameLost = false;
    }
    else if( fifoFull )                                 // Overrun error
    {
        m_fifoP--;                                      // Overwite FIFO
        frame |= dataOverrun;
    }
    if( (frame & 1<<(mDATABITS+(mPARITY > parNONE ? 1 : 0))) == 0 )         // Check Stop bit
        frame |= frameError;                            // Frame Error: wrong stop bit

    if( mPARITY > parNONE )                             // Check Parity bit
    {
        bool parity = getParity( frame );
        bool parityBit = frame & 1<<mDATABITS;
        if( parity != parityBit ) frame |= parityError; // Parity error
    }
    if( m_holdFrame && fifoFull )                       // Wait in Shift Register
    {
        m_heldFrame = frame;
        m_frameHeld = true;
    }else{
        m_fifoP++;
        m_fifo[m_fifoP] = frame;
        if( m_fifoP == 0 ) setRxFlags();                // First byte received
    }

    m_usart->byteReceived( frame & mDATAMASK );
}

uint8_t UartRx::getData()
{
    if( m_fifoP == -1 ) return 0;                    // No data available

    uint16_t frame = m_fifo[0];
    uint8_t  data = frame & mDATAMASK;

    m_fifoP--;
    if( m_fifoSize > 1 && m_fifoP == 0 )             // Advance fifo
    {
        m_fifo[0] = m_fifo[1];
        if( m_frameHeld )                            // Get frame waiting in Shift Register
        {
            m_frameHeld = false;
            m_fifo[++m_fifoP] = m_heldFrame;
        }
        setRxFlags();
    }
    else if( m_interrupt ) m_interrupt->clearFlag(); // Fifo empty

    return data;
}

void UartRx::callBack() // Rx interrupt finished
{
    if( !m_enabled || m_fifoP == -1 ) return;

    m_interrupt->clearFlag();                    // There are still data in the fifo:
    m_interrupt->raise();                        // Raise interrupt again
}

void UartRx::setRxFlags()
{
    uint16_t frame = m_fifo[0];
    if( mDATABITS == 9 ) m_usart->setBit9Rx( ( frame & (1<<8) ) ? 1 : 0 );

    m_usart->setRxFlags( frame );         // New data in Rx Reg, set new flags
    if( m_interrupt ) m_interrupt->raise();
}

