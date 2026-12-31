/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "pic18interrupt.h"
#include "pic18core.h"
#include "e_mcu.h"
#include "datautils.h"

Pic18Interrupt::Pic18Interrupt( QString name, uint16_t vector, eMcu* mcu )
              : PicInterrupt( name, vector, mcu )
{
    m_ipBits.reg = nullptr;
    m_ipBits.mask = 0;
    m_priority = 1;      // sane default until Pic18Core assigns from IP bit
    m_wasHigh = false;
}
Pic18Interrupt::~Pic18Interrupt(){}

bool Pic18Interrupt::isHighIp()
{
    return m_ipBits.reg && getRegBitsBool( m_ipBits );
}

static Pic18Core* picCpu( eMcu* mcu )
{
    return static_cast<Pic18Core*>( mcu->cpu() );
}

void Pic18Interrupt::execute()
{
    Pic18Core* cpu = picCpu( m_mcu );
    if( !cpu ){ Interrupt::execute(); return; }

    m_wasHigh = cpu->isHighPriority( this );

    // Hardware saves W/STATUS/BSR to shadow only for a (priority-enabled)
    // high-priority interrupt. In IPEN=0 compatibility mode there is no
    // shadow save (firmware there uses RETFIE 0).
    if( m_wasHigh && cpu->ipenEnabled() ) cpu->saveContext();

    cpu->enterInterrupt( m_wasHigh ); // clears GIEH/GIEL bit, disables host globals

    // m_vector in XML is the high vector (word 0x0004 = byte 0x0008);
    // low-priority vector is word 0x000C (byte 0x0018).
    uint16_t vec = m_wasHigh ? 0x0004 : 0x000C;
    m_mcu->cpu()->INTERRUPT( vec );
}

void Pic18Interrupt::exitInt()
{
    Pic18Core* cpu = picCpu( m_mcu );
    if( cpu ) cpu->exitInterrupt( m_wasHigh );
    Interrupt::exitInt();
}

void Pic18Interrupt::raise( uint8_t v )
{
    Interrupt::raise( v );
    if( v ){
        Pic18Core* cpu = picCpu( m_mcu );
        // Do not vector a priority level whose global enable is off.
        if( cpu && !cpu->globalSatisfied( this ) ) m_interrupts->remFromPending( this );
    }
}
