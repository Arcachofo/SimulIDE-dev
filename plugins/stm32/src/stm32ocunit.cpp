/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "stm32ocunit.h"

Stm32OcUnit::Stm32OcUnit( QString name )
           : eElement( name )
{
    m_pin = nullptr;
}

Stm32OcUnit::~Stm32OcUnit() {}

void Stm32OcUnit::reset()
{
}
