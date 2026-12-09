/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "i51plugin.h"
#include "i51creator.h"
#include "mcucreator.h"
#include "componentlist.h"

void I51Plugin::initialize()
{
    // Core prefix used by McuCreator to select I51Creator for 8051
    McuCreator::registerMcuCreator( "8051", new I51Creator() );

    ComponentList::self()->addLibraryItem( new LibraryItem( "I51", "Micro", "ic2.png", "I51", nullptr ) );

    ComponentList::self()->LoadCompSetAt( QDir(":/i51") );
}

void I51Plugin::terminate()
{
}
