/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include "esp32twi.h"
#include "qemudevice.h"
#include "iopin.h"
#include "simulator.h"

namespace {
constexpr twiState_t TWI_PENDING_STATE = static_cast<twiState_t>(0xfe);
}

Esp32Twi::Esp32Twi( QemuDevice* mcu, QString name, int n, uint32_t *clk, uint64_t memStart, uint64_t memEnd )
        : QemuTwi( mcu, name, n, clk, memStart, memEnd )
{
}
Esp32Twi::~Esp32Twi(){}

void Esp32Twi::reset()
{
    m_opDone = true;
    m_lastCommand = -1;

    m_arena->i2cRxData[m_number] = 0;
    m_arena->i2cRxReady[m_number] = 0;
    TwiModule::setTwiState( TWI_NO_STATE );
}

void Esp32Twi::connected( bool c )
{
    m_clkPin = m_scl;
}

void Esp32Twi::writeRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
//qDebug() <<"Esp32Twi::writeRegister"<< offset ;
    switch( offset ) {
    case 0x00: setPeriod(); break; // LOW_PERIOD
    case 0x04: writeCTR();  break; // I2C_CTR
    case 0x58: runCMD();    break; // I2C_CMD
    default: break;
    }
}

void Esp32Twi::readRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    //qDebug() << "Esp32Twi::readRegister" << offset;
    switch( offset ) {
    case 0x08:                         // I2C_STATUS
        m_arena->regData = m_twiState;
        break;
    default: break;
    }
    m_arena->qemuAction = SIM_READ;
}

void Esp32Twi::writeCTR()
{
    uint16_t data = m_eventValue;

    // bit 0: I2C_SDA_FORCE_OUT 0: direct output; 1: open drain output.
    pinMode_t sdaMode = (data & 1<<0) ? openCo : output;
    this->m_sda->setPinMode( sdaMode );

    // bit 1: I2C_SCL_FORCE_OUT 0: direct output; 1: open drain output.
    pinMode_t sclMode = (data & 1<<1) ? openCo : output;
    this->m_scl->setPinMode( sclMode );

    // bit 2: I2C_SAMPLE_SCL_LEVEL 1: sample SDA on SCL low; 0: sample SDA on SCL high.

    // bit 4: I2C_MS_MODE 1: I2C Master. 0: I2C Slave.
    twiMode_t mode = (data & 1<<4) ? TWI_MASTER : TWI_SLAVE;
    if( m_mode != mode ) setMode( mode );

    // bit 5: I2C_TRANS_START Set this bit to start sending the data in txfifo.
    //if( data & 1<<5 )
    //{
    //    masterStart();
    //    m_lastCommand = 0;
    //    //qDebug() << "Esp32Twi::writeCTR START" ;
    //}


    //esp32_i2c_do_transaction(s);
    //m_eventValue &= ~(1<<5);

    // bit 6: I2C_TX_LSB_FIRST 1: send LSB; 0: send MSB.
    // bit 7: I2C_RX_LSB_FIRST 1: receive LSB; 0: receive MSB.

}

void Esp32Twi::runCMD()
{
    // ACK_CHECK_EN,  8, 1
    // ACK_EXP     ,  9, 1
    // ACK_VAL     , 10, 1
    // I2C_CMD.ACK_VAL is the value driven by the master: 0=ACK, 1=NACK.
    bool ack = !(m_eventValue & (1<<10));
    // OPCODE      , 11, 3
    uint32_t opcode = (m_eventValue & (0b111<<11)) >> 11;

    // Invalidate the preceding completion so QEMU cannot mistake a repeated
    // ACK/NACK or STOP state for completion of this command.
    if( opcode <= 3 ) TwiModule::setTwiState( TWI_PENDING_STATE );

    switch( opcode ) {
        case 0: masterStart();     break; // RSTART
        case 1:                           // WRITE
        {
            uint32_t data = m_eventValue & 0xFF;
            bool isAddr = (m_eventValue & 1<<16) != 0; //(m_lastCommand == 0);
            if( isAddr ){
                masterStart();
                m_write = (data & 1) == 0;
                m_slaveCode = data;
                //qDebug() <<"Esp32Twi::runCMD START addr"<<data;
            }else{
                masterWrite( data, false, m_write );
                //qDebug() <<"Esp32Twi::runCMD WRITE data"<<data;
            }
        }break;
        case 2: masterRead( ack ); break; // READ
        case 3: masterStop();      break; // STOP
        case 4:                    break; // END
        default: break;
    }
    m_lastCommand = opcode;
}

void Esp32Twi::setPeriod()
{
    uint32_t period_ns = m_eventValue;
    m_clockPeriod = period_ns*1000/2;
    //qDebug() << "Esp32Twi::setPeriod" << m_clockPeriod<< 1e9/period_ns<<"Hz";
}

void Esp32Twi::setTwiState( twiState_t state )
{
    TwiModule::setTwiState( state );
 //qDebug() <<"Esp32Twi::setTwiState"<<state;
    switch( state )
    {              // MASTER
    case TWI_START    :                              // START transmitted
    case TWI_REP_START:                              // Repeated START transmitted
        //qDebug() <<"Esp32Twi::setTwiState  WRITE address"<<m_slaveCode;
        masterWrite( m_slaveCode, true, m_write );
        m_lastState = I2C_WRITE;
        break;
    case TWI_MTX_ADR_ACK:
    case TWI_MRX_ADR_ACK:
    case TWI_MTX_DATA_ACK:
    case TWI_MTX_ADR_NACK:
    case TWI_MRX_ADR_NACK:
    case TWI_MTX_DATA_NACK:
        break;
    case TWI_MRX_DATA_ACK:
    case TWI_MRX_DATA_NACK:
        m_arena->i2cRxData[m_number] = m_rxReg;
        m_arena->i2cRxReady[m_number] = 1;
        break;

        // SLAVE
    case TWI_SRX_ADR_ACK:                         // Own SLA+W received, ACK returned
    case TWI_SRX_GEN_ACK:                         // General call received, ACK returned
    case TWI_SRX_ADR_DATA_ACK:                    // data received, ACK returned
    case TWI_SRX_ADR_DATA_NACK:                   // data received, NACK returned
        //m_DR = m_rxReg;
        break;
    case TWI_SRX_GEN_DATA_ACK:                   // general call; data received, ACK returned
    case TWI_SRX_GEN_DATA_NACK:                  // general call; data received, NACK returned
        //m_DR = m_rxReg;
        break;

    case TWI_STX_ADR_ACK:                        // Own SLA+R received, ACK returned
    case TWI_STX_DATA_ACK:                       // Data transmitted, ACK received
    case TWI_STX_DATA_NACK:                      // Data transmitted, NACK received
        break;

    case TWI_NO_STATE:                    break;     // STOP transmitted, Transmission ended
    default: break;
    }

    //if( state != TWI_START ) qDebug() << "Esp32Twi::setTwiState" << state << Simulator::self()->circTime();
}
