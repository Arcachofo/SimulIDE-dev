/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "mcutwi.h"
#include "e_mcu.h"

McuTwi::McuTwi( eMcu* mcu, QString name )
      : McuPrescaled( mcu, name )
      , TwiModule( mcu->getId()+"-"+name )
{
    m_dataReg = nullptr;
    m_addrReg = nullptr;
    m_statReg = nullptr;
}

McuTwi::~McuTwi()
{
}

void McuTwi::initialize()
{
    TwiModule::initialize();

    m_prescaler = 1;
    updateFreq();
}

