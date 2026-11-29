/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "mcuspi.h"
#include "iopin.h"
#include "e_mcu.h"

McuSpi::McuSpi( eMcu* mcu, QString name )
      : McuPrescaled( mcu, name )
      , SpiModule( mcu->getId()+"-"+name )
{
    m_dataReg = nullptr;
    m_statReg = nullptr;
}

McuSpi::~McuSpi()
{
}

void McuSpi::initialize()
{
    SpiModule::initialize();
    if( m_statReg ) *m_statReg = 0;
}

/*void McuSpi::setMode( spiMode_t mode )
{
    SpiModule::setMode(  mode );
}*/
