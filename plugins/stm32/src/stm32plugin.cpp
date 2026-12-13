/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "stm32plugin.h"
#include "stm32.h"
#include "qemudevice.h"
#include "componentlist.h"

// Factory for QemuDevice::registerDevice(). Device name is the full name, e.g. "STM32F103C8"
static Component* newStm32( QString type, QString id, QString device )
{ return new Stm32( type, id, device ); }

void Stm32Plugin::initialize()
{
    // Device family used by QemuDevice::construct() for names starting with STM32
    QemuDevice::registerDevice( "STM32", newStm32 );

    // Library entry, same as the entry the host used to add
    ComponentList::self()->addLibraryItem( new LibraryItem( "STM32", "Micro", "ic2.png", "STM32", nullptr ) );
    
    ComponentList::self()->LoadCompSetAt( QDir(":/stm32"));
}

void Stm32Plugin::terminate()
{
}
