/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "z80plugin.h"
#include "z80creator.h"
#include "mcucreator.h"
#include "componentlist.h"

void Z80Plugin::initialize()
{
    // One creator serves both "Z80" and "Z80ULA" cores: findMcuCreator matches by prefix
    McuCreator::registerMcuCreator( "Z80", new Z80Creator() );

    ComponentList::self()->addLibraryItem( new LibraryItem( "Z80", "Micro", "ic2.png", "Z80", nullptr ) );

    ComponentList::self()->LoadCompSetAt( QDir(":/z80") );
}

void Z80Plugin::terminate()
{
}
