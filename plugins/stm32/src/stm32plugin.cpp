/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "stm32plugin.h"
#include "stm32.h"
#include "qemudevice.h"
#include "componentlist.h"

void Stm32Plugin::initialize()
{
    // Device family used by QemuDevice::construct() for names starting with STM32
    QemuDevice::registerDevice( "STM32", Stm32::construct );

    // Library entry, same as the entry the host used to add
    ComponentList::self()->addLibraryItem( new LibraryItem( "STM32", "Micro", "ic2.png", "STM32", nullptr ) );
    
    ComponentList::self()->LoadCompSetAt( QDir(":/stm32"));
}

void Stm32Plugin::terminate()
{
}
