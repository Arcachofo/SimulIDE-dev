/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp32c3spi.h"
#include "iopin.h"
#include "simulator.h"

Esp32C3Spi::Esp32C3Spi( QemuDevice* mcu, QString name, int n, uint32_t* clk,
                        uint64_t memStart, uint64_t memEnd )
             : QemuSpi( mcu, name, n, clk, memStart, memEnd )
{
}

void Esp32C3Spi::connected( bool c )
{
    if( c && m_mode == SPI_MASTER )
    {
        m_dataOutPin = m_MOSI;
        m_dataInPin  = m_MISO;
    }
}

void Esp32C3Spi::writeRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    switch( offset )
    {
        case 0x18: // Bridge clock period in ps.
            m_clockPeriod = m_eventValue / 2;
            if( !m_clockPeriod ) m_clockPeriod = 1;
            break;
        case 0x38: // Master enable.
            setMode( m_eventValue ? SPI_MASTER : SPI_OFF );
            break;
        case 0x40: // CPOL, write bit order, and full-duplex flag.
            m_leadEdge = (m_eventValue & 1) ? Clock_Falling : Clock_Rising;
            m_tailEdge = (m_eventValue & 1) ? Clock_Rising : Clock_Falling;
            m_sampleEdge = (m_eventValue & (1u << 2)) ? m_tailEdge : m_leadEdge;
            m_lsbFirst = !!(m_eventValue & (1u << 1));
            if( m_clkPin ) m_clkPin->setOutState( !!(m_eventValue & 1) );
            break;
        case 0x44: // Active-low chip select.
            if( m_SS ) m_SS->setOutState( m_eventValue != 0 );
            break;
        case 0x80: // One byte on the SPI wires.
            m_srReg = m_eventValue;
            StartTransaction();
            break;
        default: break;
    }
}

void Esp32C3Spi::readRegister()
{
    if( m_eventAddress - m_memStart == 0x80 )
        m_arena->regData = m_dataReg;
    else
        m_arena->regData = 0;
    m_arena->qemuAction = SIM_READ;
}

void Esp32C3Spi::endTransaction()
{
    SpiModule::endTransaction();
    m_dataReg = m_srReg;
}
