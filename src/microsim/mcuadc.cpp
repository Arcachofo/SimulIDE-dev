/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "mcuadc.h"
#include "mcupin.h"
#include "e_mcu.h"
#include "mcuinterrupts.h"
#include "simulator.h"

McuAdc::McuAdc( eMcu* mcu, QString name )
      : McuPrescaled( mcu, name )
      , eElement( mcu->getId()+"-"+name )
{
    m_ADCL = nullptr;
    m_ADCH = nullptr;

    m_fixedVref = 0;
}
McuAdc::~McuAdc(){}

void McuAdc::initialize()
{
    m_channel  = 0;
    m_chOffset = 0;
    m_enabled    = false;
    m_converting = false;
    m_leftAdjust = false;
    m_adcClock   = false;
    m_sleeping   = false;
}

void McuAdc::runEvent()
{
    if( m_leftAdjust ) m_adcValue <<= 16-m_bits;

    if( m_ADCL ) *m_ADCL = m_adcValue & 0x00FF;
    if( m_ADCH ) *m_ADCH = (m_adcValue & 0xFF00) >> 8;

    if( m_interrupt ) m_interrupt->raise();
    m_converting = false;
    endConversion();
}

void McuAdc::startConversion()
{
    if( !m_enabled ) return;
    m_converting = true;

    updtVref();

    double volt = 0;
    if( m_channel+m_chOffset < m_adcPin.size() )
        volt = m_adcPin[m_channel+m_chOffset]->getVoltage() - m_vRefN;

    double vRef = m_vRefP-m_vRefN;

    if     ( volt <= 0 || vRef <= 0 ) m_adcValue = 0; // vRef <= 0: no reference voltage
    else if( volt >= vRef           ) m_adcValue = m_maxValue;
    else                              m_adcValue = (double)m_maxValue*volt/vRef;

    Simulator::self()->addEvent( m_convTime, this );
}

void McuAdc::updtVref()
{
    m_vRefP = m_mcu->vdd();
    m_vRefN = 0;
}

void McuAdc::specialConv()
{
    qDebug() << "McuAdc::specialConv Error";
}
