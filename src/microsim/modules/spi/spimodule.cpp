/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "spimodule.h"
#include "iopin.h"
#include "simulator.h"

SpiModule::SpiModule( QString name )
         : eClockedDevice( name )
         , TransModule( name )
{
    m_MOSI = nullptr;
    m_MISO = nullptr;
    m_SS   = nullptr;

    m_dataOutPin = nullptr;
    m_dataInPin  = nullptr;
}
SpiModule::~SpiModule( ){}

void SpiModule::initialize()
{
    m_mode = SPI_OFF;

    m_srReg = 0;

    m_toggleSck = false;
    m_lsbFirst  = false;
    m_enabled   = false;
    m_useSS     = true;

    m_leadEdge   = Clock_Rising;
    m_tailEdge   = Clock_Falling;
    m_sampleEdge = Clock_Rising;
}

void SpiModule::stamp()      // Called at Simulation Start
{ /* We are just avoiding eClockedDevice::stamp() call*/ }

void SpiModule::keepClocking()
{
    m_toggleSck = true;
    Simulator::self()->addEvent( m_clockPeriod, this );
}

void SpiModule::runEvent()
{
    if( m_mode != SPI_MASTER ) return;

    if( m_toggleSck )
    {
        if( m_bitCount == 8 && m_sampleEdge != m_leadEdge ) // CPHA=1: last bit sampled in last edge, SCK is already Idle
        {
            m_toggleSck = false;
            endTransaction();
            return;
        }
        m_clkPin->toggleOutState();
        m_toggleSck = false;
        m_clkState = m_clkPin->getOutState() ? Clock_Rising : Clock_Falling;
        if( m_bitCount == 8 ) endTransaction();
        else                  step();
    }
}

void SpiModule::voltChanged() // Called in Slave mode on SCK or SS changes
{
    if( m_mode != SPI_SLAVE ) return;

    updateClock();

    bool enabled = true;
    bool edge    = m_clkState == Clock_Rising || m_clkState == Clock_Falling;
    if( m_useSS && m_SS ) enabled = !m_SS->getInpState(); // SS active LOW

    if( enabled != m_enabled ) // Enabling or Disabling
    {
        if( enabled && !m_enabled )                 // Enabling
        {
            m_clkPin->changeCallBack( this, true );
            resetSR();
            writeSlaveBit();
            if( m_useSS && m_SS ) edge = false;     // SCK could change while disabled
        }else{                                      // Disabling
            m_clkPin->changeCallBack( this, false );
            if( m_bitCount ) m_srReg = 0;// Reset SPI Logic (if no bit was sent yet, byte to send is still valid)
        }
        if( m_useSS && m_SS ) ssChanged( enabled ); // Used by AVR
        m_enabled = enabled;
    }
    if( !enabled || !edge ) return;

    step();
}

void SpiModule::endTransaction()
{
    if( m_mode == SPI_MASTER ){
        if( m_dataOutPin) m_dataOutPin->setOutState( true );
        printOut( m_txReg );
        printIn( m_srReg );
    }
    else resetSR();
}

void SpiModule::StartTransaction()
{
    //qDebug() <<"SpiModule::StartTransaction"<<this->getId() << m_mode<<m_bitCount;
    if( m_mode == SPI_SLAVE ) // New byte to send: first bit must be ready before first edge
    {
        if( m_bitCount ) return;
        resetSR();
        if( m_enabled && m_sampleEdge == m_leadEdge ) writeSlaveBit();
        return;
    }
    resetSR();
    Simulator::self()->cancelEvents( this );
    if( m_sampleEdge == m_leadEdge ) // Sample in first Leading Edge => setup now
    {
        //m_clkState = m_tailEdge; // Force setup
        step();
    }
    else if( m_mode == SPI_MASTER ) keepClocking();
}

void SpiModule::resetSR()
{
    m_txReg = m_srReg;
    m_bitCount = 0;
    if( m_lsbFirst )
    {
        m_outBit = 1;
        m_inBit  = 1<<7;
    }else{
        m_outBit = 1<<7;
        m_inBit  = 1;
    }
}

void SpiModule::writeSlaveBit() // m_srReg is not shifted in Slave mode (Only if dataOut Pin exist)
{
    uint8_t outBit = m_lsbFirst ? 1<<m_bitCount : 0x80>>m_bitCount;
    if( m_dataOutPin ) m_dataOutPin->scheduleState( (m_srReg & outBit)>0, 0 );
}

void SpiModule::slaveStep()
{
    if( m_clkState == m_sampleEdge )         // Read one bit: byte received is saved in m_txReg
    {
        bool bit = m_dataInPin->getInpState();
        if( m_lsbFirst ) m_txReg = (m_txReg>>1) | (bit ? 0x80 : 0);
        else             m_txReg = (m_txReg<<1) | (bit ? 1 : 0);

        m_bitCount++;
        if( m_bitCount == 8 && m_sampleEdge != m_leadEdge ) endSlaveByte(); // CPHA=1: last bit sampled in last edge
    }else{
        if( m_bitCount == 8 ) endSlaveByte();
        writeSlaveBit();
    }
}

void SpiModule::endSlaveByte()
{
    m_srReg = m_txReg;
    endTransaction();   // Next byte to send can be written to m_srReg here
}

void SpiModule::step()
{
    if( m_mode == SPI_SLAVE ) { slaveStep(); return; }
    if( m_mode == SPI_MASTER ) keepClocking();

    //qDebug() <<"SpiModule::step"<< m_elmId << m_bitCount;

    if( m_clkState == m_sampleEdge )         //Read one bit
    {
        m_bitCount++;

        if( m_dataInPin->getInpState() ) m_srReg |= m_inBit;
    }else{
        if( m_bitCount == 8 ) endTransaction();
        if( m_dataOutPin ) m_dataOutPin->scheduleState( (m_srReg & m_outBit)>0, 0 );// Write one bit (Only if dataOut Pin exist)

        if( m_lsbFirst ) m_srReg >>= 1;
        else             m_srReg <<= 1;
    }
}

void SpiModule::setMode( spiMode_t mode )
{
    if( mode == m_mode ) return;
    m_mode = mode;
    //qDebug() <<"SpiModule::setMode"<<this->getId() << mode << m_mode;
    m_dataOutPin = nullptr;
    m_dataInPin  = nullptr;

    if( mode == SPI_OFF )
    {
        if( m_MOSI )   m_MOSI->changeCallBack( this, false );
        if( m_MISO )   m_MISO->changeCallBack( this, false );
        if( m_clkPin ) m_clkPin->changeCallBack( this, false );
        if( m_SS )     m_SS->changeCallBack( this, false );
    }
    else if( mode == SPI_MASTER )
    {
        if( !m_MOSI || !m_MISO || !m_clkPin ) { m_mode = SPI_OFF; return; }
        if( m_SS ) m_SS->changeCallBack( this, false );
        m_clkPin->changeCallBack( this, false );
        m_dataOutPin = m_MOSI;
        m_dataInPin  = m_MISO;
    }
    else if( mode == SPI_SLAVE )
    {
        if( !m_MOSI || !m_clkPin ) { m_mode = SPI_OFF; return; }
        m_dataOutPin = m_MISO;
        m_dataInPin  = m_MOSI;
        m_enabled  = false;
        m_bitCount = 0;
        m_clkPin->changeCallBack( this, true );

        if( m_SS ){
            m_SS->changeCallBack( this, m_useSS );
            SpiModule::voltChanged();
        }
    }
    if( m_dataOutPin && m_mode == SPI_MASTER ) m_dataOutPin->setOutState( true );
}

void SpiModule::setUseSS( bool u )
{
    if( m_useSS == u ) return;
    m_useSS = u;

    if( m_SS ){
        m_SS->changeCallBack( this, m_useSS );
        SpiModule::voltChanged();
    }
}

void SpiModule::setPins( IoPin* mosi, IoPin* miso, IoPin* clk, IoPin* ss )
{
    setMosiPin( mosi );
    setMisoPin( miso );
    setClockPin( clk );
    setSsPin( ss );
}
