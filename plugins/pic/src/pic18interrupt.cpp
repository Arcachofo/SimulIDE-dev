/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "pic18interrupt.h"
#include "e_mcu.h"
#include "datautils.h"

Pic18Interrupt::Pic18Interrupt( QString name, uint16_t vector, eMcu* mcu )
                : Interrupt( name, vector, mcu )
{
    m_ipBits.reg = nullptr;
    m_ipBits.mask = 0;
    m_peripheral = false;

    m_autoClear = false;
    m_wakeup = 0xFF;     // Any interrupt enabled wakes up the MCU
}
Pic18Interrupt::~Pic18Interrupt(){}

bool Pic18Interrupt::isHighIp() // No priority bit: always high (INT0)
{
    return !m_ipBits.reg || getRegBitsBool( m_ipBits );
}
