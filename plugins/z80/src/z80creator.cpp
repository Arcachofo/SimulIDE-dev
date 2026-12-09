/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "z80creator.h"
#include "z80core.h"
#include "ula_zx48k.h"

Z80Creator::Z80Creator()
{
}
Z80Creator::~Z80Creator() {}

Cpu8bits* Z80Creator::createCore( eMcu* eMcu )
{
    if( m_core == "Z80ULA" ) return new ULA_ZX48k( eMcu );
    return new Z80Core( eMcu );
}
