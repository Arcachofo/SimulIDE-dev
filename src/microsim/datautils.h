/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QStringList>

#include "mcutypes.h"

class DataSpace;

MAINMODULE_EXPORT uint8_t getBitMask( QStringList bitList, DataSpace* mcu ); // Get mask for a group of bits in a Register

MAINMODULE_EXPORT regBits_t getRegBits( QString bitNames, DataSpace* mcu ); // Get a set of consecutive bits in a Register

static inline uint8_t overrideBits( uint8_t val, regBits_t bits ) // Replace bits in val with current value in register bits.reg
{
    return (val & ~bits.mask) | (*(bits.reg) & bits.mask);
}

static inline void replaceBits( uint8_t val, regBits_t bits ) // Replace bits in register with value
{
    *bits.reg &= ~bits.mask;
    *bits.reg |= val & bits.mask;
}

static inline uint8_t getRegBits( uint8_t val, regBits_t rb )
{
    return (val & rb.mask);
}

static inline uint8_t getRegBitsVal( regBits_t rb )
{
    return (*rb.reg & rb.mask)>>rb.bit0;
}

static inline uint8_t getRegBitsVal( uint8_t val, regBits_t rb )
{
    return (val & rb.mask)>>rb.bit0;
}

static inline uint8_t getRegBitsBool( regBits_t rb )
{
    return (*rb.reg & rb.mask) > 0;
}

static inline uint8_t getRegBitsBool( uint8_t val, regBits_t rb )
{
    return (val & rb.mask) > 0;
}

static inline void setRegBits( regBits_t bits )
{
    *(bits.reg) |= bits.mask;
}

static inline void clearRegBits( regBits_t bits ) // Clear bits in a Register
{
    *(bits.reg) &= ~bits.mask;
}

static inline void writeRegBits( regBits_t bits, bool value ) // Set/Clear bits in a Register
{
    if( value ) setRegBits( bits );
    else        clearRegBits( bits );
}

MAINMODULE_EXPORT void writeBitsToReg( regBits_t bits, bool value, DataSpace* mcu ); // Write bits in a Register calling watchers

