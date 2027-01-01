/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "picsleep.h"
#include "regwatcher.h"
#include "e_mcu.h"

PicSleep::PicSleep( eMcu* mcu, QString name )
        : McuSleep( mcu, name )
{
    m_enabled = true;
    m_sleepMode = 1;
}
PicSleep::~PicSleep(){}

void PicSleep::setup()
{
    if( m_mcu->bitRegs()->contains("IDLEN") ) watchBitNames("IDLEN", R_WRITE, this, &PicSleep::setIdle, m_mcu );
}

void PicSleep::setIdle( uint8_t idle ) // PIC18 Idle modes: only the CPU stops
{
    m_sleepMode = idle ? 8 : 1;        // Modules only sleep in modes 0 to 7
}
