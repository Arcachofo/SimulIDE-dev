/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp8266spi.h"
#include "iopin.h"
#include "simulator.h"

// Default half period until the firmware programs the clock (1 MHz).
#define ESP8266_SPI_DEFAULT_HALF_PERIOD_PS 500000

Esp8266Spi::Esp8266Spi( QemuDevice* mcu, QString name, int n, uint32_t* clk,
                        uint64_t memStart, uint64_t memEnd, IoPin* dummyPin )
          : QemuSpi( mcu, name, n, clk, memStart, memEnd )
          , m_dummyPin( dummyPin )
{
    SpiModule::initialize(); // Mode OFF and default edges/flags
    m_dataReg = 0;
    m_busy = false;
    m_clockPeriod = ESP8266_SPI_DEFAULT_HALF_PERIOD_PS;
}

Esp8266Spi::~Esp8266Spi() {}

void Esp8266Spi::reset()
{
    setMode( SPI_OFF );
    SpiModule::initialize();
    m_dataReg = 0;
    m_busy = false;
    m_clockPeriod = ESP8266_SPI_DEFAULT_HALF_PERIOD_PS;
    applyPinModes();
}

void Esp8266Spi::StartTransaction()
{
    m_busy = true;
    SpiModule::StartTransaction();
}

// Called by Esp8266Pin when a pad is routed to one of the HSPI functions.
// The pad pointer has already been stored in m_MOSI/m_MISO/m_clkPin/m_SS.
void Esp8266Spi::connected( bool c )
{
    applyPinModes();
    if( c && m_mode == SPI_MASTER )
    {
        m_dataOutPin = m_MOSI;
        m_dataInPin  = m_MISO;
    }
}

// The ESP8266 IO_MUX OE bit is stored but not used for direction, so the
// pad direction is derived from the HSPI mode here. Dummy pins are never
// reconfigured.
void Esp8266Spi::applyPinModes()
{
    pinMode_t outDir = ( m_mode == SPI_MASTER ) ? output : input;

    if( m_MOSI   && m_MOSI   != m_dummyPin ) m_MOSI->setPinMode( outDir );
    if( m_clkPin && m_clkPin != m_dummyPin ) m_clkPin->setPinMode( outDir );
    if( m_SS     && m_SS     != m_dummyPin ) m_SS->setPinMode( outDir );
    if( m_MISO   && m_MISO   != m_dummyPin ) m_MISO->setPinMode( input );
}

void Esp8266Spi::writeRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    switch( offset )
    {
        case 0x18: // Clock period in ps; SimulIDE uses the half period.
            m_clockPeriod = m_eventValue / 2;
            if( !m_clockPeriod ) m_clockPeriod = 1;
            break;

        case 0x38: // Master enable.
            setMode( m_eventValue ? SPI_MASTER : SPI_OFF );
            applyPinModes();
            break;

        case 0x40: // CPOL, bit order and CPHA.
            m_leadEdge = (m_eventValue & 1) ? Clock_Falling : Clock_Rising;
            m_tailEdge = (m_eventValue & 1) ? Clock_Rising : Clock_Falling;
            m_sampleEdge = (m_eventValue & (1u << 2)) ? m_tailEdge : m_leadEdge;
            m_lsbFirst = !!(m_eventValue & (1u << 1));
            if( m_clkPin ) m_clkPin->setOutState( !!(m_eventValue & 1) );
            break;

        case 0x44: // Chip select level.
            if( m_SS ) m_SS->setOutState( m_eventValue != 0 );
            break;

        case 0x80: // One byte on the SPI wires.
            m_srReg = m_eventValue;
            StartTransaction();
            break;

        default: break;
    }
}

void Esp8266Spi::readRegister()
{
    switch( m_eventAddress - m_memStart )
    {
        case 0x80: m_arena->regData = m_dataReg; break;
        case 0x84: m_arena->regData = m_busy ? 1 : 0; break;
        default:   m_arena->regData = 0; break;
    }
    m_arena->qemuAction = SIM_READ;
}

void Esp8266Spi::endTransaction()
{
    SpiModule::endTransaction();
    m_dataReg = m_srReg;
    m_busy = false;
}
