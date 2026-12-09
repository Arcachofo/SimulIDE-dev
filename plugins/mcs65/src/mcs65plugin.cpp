/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "mcs65plugin.h"
#include "mcs65creator.h"
#include "mcucreator.h"
#include "componentlist.h"

void Mcs65Plugin::initialize()
{
    // Core prefix used by McuCreator to select Mcs65Creator for 6502
    McuCreator::registerMcuCreator( "6502", new Mcs65Creator() );

    ComponentList::self()->addLibraryItem( new LibraryItem( "MCS65", "Micro", "ic2.png", "MCS65", nullptr ) );

    ComponentList::self()->LoadCompSetAt( QDir(":/mcs65") );
}

void Mcs65Plugin::terminate()
{
}
