/***************************************************************************
 *   Copyright (C) 2022 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "piceeprom.h"
#include "pic18core.h"
#include "datautils.h"
#include "e_mcu.h"
#include "simulator.h"

PicEeprom::PicEeprom( eMcu* mcu, QString name )
         : McuEeprom( mcu, name )
{
}
PicEeprom::~PicEeprom(){}

void PicEeprom::setup()
{
    m_EEPGD = getRegBits("EEPGD", m_mcu );
    m_WRERR = getRegBits("WRERR", m_mcu );
    m_WREN  = getRegBits("WREN", m_mcu );
    m_WR    = getRegBits("WR", m_mcu );
    m_RD    = getRegBits("RD", m_mcu );
}

void PicEeprom::initialize()
{
    m_writeEnable = false;
    m_nextCycle = 0;
    m_wrMask = 0;
    McuEeprom::initialize();
}

void PicEeprom::runEvent() // Write cycle end reached
{
    writeEeprom();
    clearRegBits( m_WR );
    m_interrupt->raise();
    m_wrMask = 0;
}

void PicEeprom::configureA( uint8_t newEECON1 ) // EECR is being written
{
    if( getRegBitsBool( newEECON1, m_EEPGD ) ) // PGM operation
        return;

    if( m_writeEnable ) // Write enabled
    {
        m_writeEnable = false;

        if( m_mcu->cycle() == m_nextCycle ) // Must happen in next cycle
        {
            bool wren = getRegBitsBool( newEECON1, m_WREN );
            bool write = wren && getRegBitsBool( newEECON1, m_WR );
            if( write )
            {
                m_wrMask = m_WR.mask; // Don't clear WR until write finished
                Simulator::self()->addEvent( 5e9, this ); // Write time = 5 ms
            }
        }
        m_nextCycle = 0;
    }
    else if( getRegBitsBool( newEECON1, m_RD ) ) // Read enable
    {
        readEeprom();
    }
    newEECON1 &= ~(m_WR.mask);                                    // Clear WR if not in write cycle
    m_mcu->m_regOverride = (newEECON1 | m_wrMask) & ~(m_RD.mask); // Clear RD, set WR if in write cycle
}

void PicEeprom::configureB( uint8_t newEECON2 )
{
    if     ( newEECON2 == 0x55 ) m_nextCycle = m_mcu->cycle()+2;
    else if( newEECON2 == 0xAA )
    {
        uint64_t cycle = m_mcu->cycle();
        if( cycle == m_nextCycle )
        {
            m_nextCycle = cycle+1;
            m_writeEnable = true;
        }
    }
    m_mcu->m_regOverride = 0; // Don't write value (this is not a physical register).
}

//------------------------------------------------------
//-- PIC18 ---------------------------------------------

PicEeprom18::PicEeprom18( eMcu* mcu, QString name )
           : PicEeprom( mcu, name )
{
}
PicEeprom18::~PicEeprom18(){}

void PicEeprom18::setup()
{
    PicEeprom::setup();
    m_CFGS = getRegBits("CFGS", m_mcu );
    m_FREE = getRegBits("FREE", m_mcu );
}

void PicEeprom18::configureA( uint8_t newEECON1 )
{
    bool config = getRegBitsBool( newEECON1, m_CFGS );
    bool flash  = getRegBitsBool( newEECON1, m_EEPGD );

    if( !config && !flash ){ PicEeprom::configureA( newEECON1 ); return; }

    bool unlocked = m_writeEnable && m_mcu->cycle() == m_nextCycle; // 0x55 and 0xAA written just before
    m_writeEnable = false;
    m_nextCycle = 0;

    if( unlocked && getRegBitsBool( newEECON1, m_WREN ) && getRegBitsBool( newEECON1, m_WR ) )
    {
        Pic18Core* core = dynamic_cast<Pic18Core*>( m_mcu->cpu() );
        if( core && !config )               /// Configuration words can't be written by the program
        {
            core->writeFlash( getRegBitsBool( newEECON1, m_FREE ) );
            newEECON1 &= ~m_FREE.mask;
            m_interrupt->raise();
        }
    }
    m_mcu->m_regOverride = (newEECON1 & ~(m_WR.mask | m_RD.mask)) | m_wrMask;
}

/*void PicEeprom::writeEeprom()
{
    uint8_t data = *m_dataReg;
    uint64_t time;

    switch( m_mode )
    {
        case 0:     // 3.4 ms - Erase and Write in one operation (Atomic Operation)
            time = 3400*1e6; // picoseconds
            break;
        case 1:     // 1.8 ms - Erase Only
            data = 0xFF;
            // fallthrough
        case 2:     // 1.8 ms - Write Only
            time = 1800*1e6; // picoseconds
            break;
    }
    m_mcu->setRomValue( m_address, data );
    m_mcu->cyclesDone += 2;

    Simulator::self()->addEvent( time, this ); // Shedule Write cycle end
}*/

