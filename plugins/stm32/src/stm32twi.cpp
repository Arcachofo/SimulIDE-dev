/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include "stm32twi.h"
#include "qemudevice.h"
#include "iopin.h"
#include "simulator.h"

#define CR1_OFFSET 0x00
#define CR2_OFFSET 0x04
#define DR_OFFSET  0x10
#define CCR_OFFSET 0x1c

#define I2C_BRIDGE_ADDRESS (1<<15)
#define I2C_BRIDGE_READ    (1<<14)
#define I2C_BRIDGE_ACK     (1<<13)
#define I2C_BRIDGE_STOP    (1<<12)

#define PE_bit    (1<<0)
#define START_bit (1<<8)
#define ACK_bit   (1<<10)

Stm32Twi::Stm32Twi(QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
        : QemuTwi( mcu, name, n, clk, memStart, memEnd )
{
}
Stm32Twi::~Stm32Twi(){}

void Stm32Twi::reset()
{
    m_CR1  = 0;
    m_CR2  = 0;
    m_CCR  = 0;
    m_enabled = false;
    m_arena->i2cRxReady[m_number] = 0;
}

void Stm32Twi::writeRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;

    switch (offset) {
    case CR1_OFFSET: writeCR1( m_eventValue ); break;
    case CR2_OFFSET: writeCR2( m_eventValue ); break;
    case DR_OFFSET:  writeDR(  m_eventValue ); break;
    case CCR_OFFSET:
        m_CCR = m_eventValue;
        updateFrequency();
        break;

    default:         write();                  break;
    }
}

void Stm32Twi::readRegister()
{
    m_arena->regData = m_twiState;
    m_arena->qemuAction = SIM_READ;
}

void Stm32Twi::writeCR1( uint16_t newCR1 )
{
    if( m_CR1 == newCR1 ) return;
    m_CR1 = newCR1;

    m_sendACK = (newCR1 & ACK_bit) ? true : false;
    bool enabled = newCR1 & PE_bit;  // Bit 0 PE:        Peripheral enable
    if( m_enabled != enabled )
    {
        if( enabled )              /// Enable TWI
        {
            setMode( TWI_MASTER );        // FIXME
            m_sda->setPinMode( openCo );
            //m_sda->controlPin( true, true ); // Get control of MCU PIns
            m_scl->setPinMode( openCo );
            //m_scl->controlPin( true, true );

        }
        else                      /// Disable TWI
        {
            setMode( TWI_OFF );
            //m_sda->controlPin( false, false ); // Release control of MCU PIns
            //m_scl->controlPin( false, false );

            m_CR1 &= ~START_bit;
        }
        m_enabled = enabled;
        if( !enabled ) return;               // Not enabled, do nothing
    }
                                    // Bit 1 SMBUS:     SMBus mode
                                    // Bit 2            Reserved, must be kept at reset value
                                    // Bit 3 SMBTYPE:   SMBus type
                                    // Bit 4 ENARP:     ARP enable
                                    // Bit 5 ENPEC:     PEC enable
    if( newCR1 & START_bit )        // Bit 8 START:     Start generation
    {
        m_CR1 &= ~START_bit;
        if( m_mode == TWI_MASTER ) {
            masterStart();
        }
    }
}

void Stm32Twi::writeCR2( uint16_t newCR2 )
{
    m_CR2 = newCR2;

    // Bit 10 ITBUFEN: Buffer interrupt enable
    // Bit 9  ITEVTEN: Event  interrupt enable
    // Bit 8  ITERREN: Error  interrupt enable

    updateFrequency();
}

void Stm32Twi::updateFrequency()
{
    double pclkHz = (m_CR2 & 0x3f) * 1e6;
    uint32_t ccr = m_CCR & 0x0fff;
    uint32_t clocks;

    if( pclkHz < 2e6 ) pclkHz = 2e6;
    if( ccr == 0 ) ccr = 1;

    if( m_CCR & (1<<15) )
        clocks = ccr * ((m_CCR & (1<<14)) ? 25 : 3);
    else
        clocks = ccr * 2;

    double freqKHz = pclkHz / clocks / 1000.0;
    if( m_freq != freqKHz*1000.0 )
    {
        TwiModule::setFreqKHz( freqKHz );
    }
}

void Stm32Twi::writeDR( uint16_t newDR )
{
    if( newDR & I2C_BRIDGE_STOP )
    {
        masterStop();
    }
    else if( newDR & I2C_BRIDGE_READ )
    {
        bool ack = newDR & I2C_BRIDGE_ACK;
        masterRead( ack );
    }
    else if( newDR & I2C_BRIDGE_ADDRESS )
    {
        newDR &= 0xFF;
        bool write = (newDR & 1) == 0;
        masterWrite( newDR, true, write );
    }
    else {
        masterWrite( newDR, false, true ); // I2C_WRITE
    }
}

void Stm32Twi::readByte() // 8 bit read, now we will ACK/NACK
{
    m_arena->i2cRxData[m_number] = m_rxReg;
    m_arena->i2cRxReady[m_number] = 1;
    TwiModule::readByte();
}

void Stm32Twi::setTwiState( twiState_t state )
{
    TwiModule::setTwiState( state );
}
