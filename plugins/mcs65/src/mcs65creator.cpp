/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "mcs65creator.h"
#include "mcs65core.h"

Mcs65Creator::Mcs65Creator()
{
}
Mcs65Creator::~Mcs65Creator() {}

Cpu8bits* Mcs65Creator::createCore( eMcu* eMcu )
{
    return new Mcs65Cpu( eMcu );
}
