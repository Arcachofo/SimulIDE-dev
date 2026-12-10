/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "datautils.h"
#include "mcudataspace.h"

MAINMODULE_EXPORT uint8_t getBitMask( QStringList bitList, DataSpace* mcu ) // Get mask for a group of bits in a Register
{
    uint8_t bitMask = 0;
    for( QString bitName : bitList ) bitMask |= mcu->bitMasks()->value( bitName.remove(" ") );
    return bitMask;
}

MAINMODULE_EXPORT regBits_t getRegBits( QString bitNames, DataSpace* mcu ) // Get a set of bits in a Register
{
    regBits_t regBits;
    QStringList bitList = bitNames.split(",");

    uint8_t mask = getBitMask( bitList, mcu );
    regBits.mask = mask;

    for( regBits.bit0=0; regBits.bit0<8; ++regBits.bit0 ) // Rotate mask to get initial bit
    {
        if( mask & 1 ) break;
        mask >>= 1;
    }
    regBits.regAddr = mcu->bitRegs()->value( bitList.first() );
    uint8_t* ram = mcu->getRam();
    regBits.reg = ram + regBits.regAddr;

    return regBits;
}

MAINMODULE_EXPORT void writeBitsToReg( regBits_t bits, bool value, DataSpace* mcu ) // Set/Clear bits in a Register
{
    if( value ) mcu->writeReg( bits.regAddr, *bits.reg |  bits.mask);
    else        mcu->writeReg( bits.regAddr, *bits.reg & ~bits.mask);
}
